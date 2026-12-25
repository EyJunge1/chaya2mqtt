#include "audio.hpp"

#include "audio_config.hpp"
#include "audio_drain_pure.hpp"
#include "audio_pure.hpp"

#include "async/task_config.hpp"
#include "async/task_handles.hpp"
#include "config/app_config.hpp"
#include "diag/stack_monitor.hpp"
#include "diag/task_watchdog.hpp"
#include "hw/pcf85063_hold.hpp"
#include "hw/pins.hpp"
#include "hw/shtc3_hold.hpp"
#include "wifi/wlan.hpp"

#include <Arduino.h>
#include <Wire.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <driver/gpio.h>
#include <driver/i2s_std.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <mutex>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("AUDIO");

namespace {

std::atomic<bool> s_codecPresent{false};
std::mutex s_probeMutex;
constexpr i2s_chan_config_t kTxConfig = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
uint32_t s_stackLog = 0;
std::atomic<bool> s_txPending{false};
std::atomic<bool> s_rxPending{false};

/** Waveshare 07_Audio_out: PA_EN LOW = audio power on; PA_CTRL HIGH = amp on. */
void paAudioPowerOff() {
    digitalWrite(pins::kPaCtrl, LOW);
    digitalWrite(pins::kPaEn, HIGH);
}

void paAudioPowerOnAmpOff() {
    digitalWrite(pins::kPaCtrl, LOW);
    digitalWrite(pins::kPaEn, LOW);
}

/** Same levels as Waveshare 07_Audio_out setup(). */
void paAudioPowerAndAmpOn() {
    digitalWrite(pins::kPaEn, LOW);
    digitalWrite(pins::kPaCtrl, HIGH);
}

bool es8311Write(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(kEs8311I2cAddr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

/**
 * Mic input/volume off without touching SYSTEM_REG0E.
 * Safe during playback after Waveshare sets 0x0E for the DAC path.
 */
void es8311MuteMicOnly() {
    (void)es8311Write(0x14, 0x00); // no LINSEL / DMIC, PGA 0 dB
    (void)es8311Write(0x16, 0x00);
    (void)es8311Write(0x17, 0x00); // ADC volume -95.5 dB
}

/** Datasheet defaults: PDN_PGA + PDN_MOD (and related) — idle / post-playback only. */
void es8311PowerDownAdcPath() {
    (void)es8311Write(0x0E, 0x6A);
    (void)es8311Write(0x0D, 0xFC);
}

/** Mic routing mute + ADC analog power-down (not for mid-playback). */
void es8311ShutDownCapturePath() {
    es8311MuteMicOnly();
    es8311PowerDownAdcPath();
}

/**
 * After PA rail off / I2S channel deleted: park the bus so mic capture pins
 * cannot float. ASDOUT is input-only from the codec — pulldown; others drive LOW.
 */
void i2sBusHoldOff() {
    pinMode(pins::kI2sMclk, OUTPUT);
    digitalWrite(pins::kI2sMclk, LOW);
    pinMode(pins::kI2sSclk, OUTPUT);
    digitalWrite(pins::kI2sSclk, LOW);
    pinMode(pins::kI2sLrck, OUTPUT);
    digitalWrite(pins::kI2sLrck, LOW);
    pinMode(pins::kI2sDsdin, OUTPUT);
    digitalWrite(pins::kI2sDsdin, LOW);
    pinMode(pins::kI2sAsdout, INPUT_PULLDOWN);
}

bool es8311ProbeAndMuteMic() {
    paAudioPowerOnAmpOff();
    delay(8);
    if (!es8311Write(0x00, 0x1F)) {
        paAudioPowerOff();
        i2sBusHoldOff();
        return false;
    }
    delay(20);
    (void)es8311Write(0x00, 0x00);
    es8311ShutDownCapturePath();
    paAudioPowerOff();
    i2sBusHoldOff();
    return true;
}

/** Espressif/Waveshare volume: ((vol * 256) / 100) - 1 for vol 1..100. */
uint8_t dacVolumeRegister(uint8_t volume0to100) {
    if (volume0to100 == 0U) {
        return 0;
    }
    return static_cast<uint8_t>((static_cast<uint16_t>(volume0to100) * 256U) / 100U - 1U);
}

/**
 * Register sequence aligned with Waveshare ESP32-S3-ePaper-1.54G 07_Audio_out
 * (es8311_init + clock coeffs for MCLK = 256×fs).
 */
bool es8311PreparePlayback(uint8_t volume0to100) {
    if (!es8311Write(0x00, 0x1F)) {
        return false;
    }
    delay(20);
    (void)es8311Write(0x00, 0x00);
    (void)es8311Write(0x00, 0x80); // CSM on before clock/fmt (Waveshare es8311_init)
    // Clock: MCLK from pin, all clocks on; 24 kHz @ MCLK 6.144 MHz (256×fs).
    (void)es8311Write(0x01, 0x3F);
    (void)es8311Write(0x02, 0x00); // pre_div=1, pre_multi=1x
    (void)es8311Write(0x03, 0x10); // adc_osr
    (void)es8311Write(0x04, 0x10); // dac_osr
    (void)es8311Write(0x05, 0x00); // adc/dac div = 1
    (void)es8311Write(0x06, 0x03); // bclk_div = 4
    (void)es8311Write(0x07, 0x00);
    (void)es8311Write(0x08, 0xFF); // lrck divider
    // SDP 16-bit I2S slave (resolution bits = 3 << 2).
    (void)es8311Write(0x09, 0x0C);
    (void)es8311Write(0x0A, 0x0C);
    (void)es8311Write(0x0D, 0x01); // analog power up
    (void)es8311Write(0x0E, 0x02); // analog PGA / path (must not clear for DAC)
    es8311MuteMicOnly();
    (void)es8311Write(0x12, 0x00); // DAC power up
    (void)es8311Write(0x13, 0x10); // HP drive
    (void)es8311Write(0x1C, 0x6A);
    (void)es8311Write(0x37, 0x08);
    (void)es8311Write(0x32, dacVolumeRegister(volume0to100));
    (void)es8311Write(0x31, 0x00); // unmute
    return true;
}

void es8311MuteAndSleep() {
    (void)es8311Write(0x31, 0x60);
    es8311ShutDownCapturePath();
}

bool i2sStart(i2s_chan_handle_t *outTx) {
    i2s_chan_handle_t tx = nullptr;
    if (i2s_new_channel(&kTxConfig, &tx, nullptr) != ESP_OK) {
        return false;
    }
    i2s_std_config_t stdCfg = {};
    stdCfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(kAudioSampleRateHz);
    stdCfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    // Waveshare 07_Audio_out: mono left (not stereo).
    stdCfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    stdCfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    stdCfg.gpio_cfg.mclk = static_cast<gpio_num_t>(pins::kI2sMclk);
    stdCfg.gpio_cfg.bclk = static_cast<gpio_num_t>(pins::kI2sSclk);
    stdCfg.gpio_cfg.ws = static_cast<gpio_num_t>(pins::kI2sLrck);
    stdCfg.gpio_cfg.dout = static_cast<gpio_num_t>(pins::kI2sDsdin);
    stdCfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(tx, &stdCfg) != ESP_OK) {
        (void)i2s_del_channel(tx);
        return false;
    }
    if (i2s_channel_enable(tx) != ESP_OK) {
        (void)i2s_del_channel(tx);
        return false;
    }
    *outTx = tx;
    return true;
}

void i2sStop(i2s_chan_handle_t tx) {
    if (tx == nullptr) {
        return;
    }
    (void)i2s_channel_disable(tx);
    (void)i2s_del_channel(tx);
}

void writeTone(i2s_chan_handle_t tx, uint32_t durationMs, float hz, float amplitude) {
    static constexpr size_t kChunkFrames = 128;
    int16_t mono[kChunkFrames];
    const float twoPi = 6.28318530718f;
    const uint32_t total = (kAudioSampleRateHz * durationMs) / 1000U;
    uint32_t done = 0;
    while (done < total) {
        const size_t n = ((total - done) < kChunkFrames) ? (total - done) : kChunkFrames;
        for (size_t i = 0; i < n; ++i) {
            const float t = static_cast<float>(done + i) / static_cast<float>(kAudioSampleRateHz);
            const float env = 1.0f - (static_cast<float>(done + i) / static_cast<float>(total));
            const float s = sinf(twoPi * hz * t) * amplitude * env;
            mono[i] = static_cast<int16_t>(s * 28000.0f);
        }
        size_t written = 0;
        const esp_err_t err = i2s_channel_write(tx, mono, n * sizeof(int16_t), &written, 200);
        chayaTaskWatchdogReset();
        if (err != ESP_OK || written < sizeof(int16_t)) {
            break;
        }
        done += static_cast<uint32_t>(written / sizeof(int16_t));
    }
}

void writeSilence(i2s_chan_handle_t tx, uint32_t durationMs) {
    static constexpr size_t kChunkFrames = 128;
    int16_t mono[kChunkFrames]{};
    const uint32_t total = (kAudioSampleRateHz * durationMs) / 1000U;
    uint32_t done = 0;
    while (done < total) {
        const size_t n = ((total - done) < kChunkFrames) ? (total - done) : kChunkFrames;
        size_t written = 0;
        const esp_err_t err = i2s_channel_write(tx, mono, n * sizeof(int16_t), &written, 200);
        chayaTaskWatchdogReset();
        if (err != ESP_OK || written < sizeof(int16_t)) {
            break;
        }
        done += static_cast<uint32_t>(written / sizeof(int16_t));
    }
}

void playConfiguredKind(i2s_chan_handle_t tx, AudioMsg::Kind kind, float amp) {
    writeSilence(tx, 80);
    if (kind == AudioMsg::Kind::Tx) {
        writeTone(tx, configGetAudioTxMs(), static_cast<float>(configGetAudioTxHz()), 0.95f * amp);
    } else {
        writeTone(tx, configGetAudioRxMs(), static_cast<float>(configGetAudioRxHz()), 0.95f * amp);
    }
}

bool playbackAllowedNow(AudioMsg::Kind kind) {
    uint8_t hour = 0;
    const bool synced = wlanNtpSynced();
    if (synced) {
        const time_t now = time(nullptr);
        struct tm t{};
        if (localtime_r(&now, &t) != nullptr) {
            hour = static_cast<uint8_t>(t.tm_hour);
        }
    }
    const bool kindEnabled = kind == AudioMsg::Kind::Tx ? configGetAudioTxEnabled() : configGetAudioRxEnabled();
    const uint8_t volume = kind == AudioMsg::Kind::Tx ? configGetAudioTxVolume() : configGetAudioRxVolume();
    return audioPlaybackAllowed(kindEnabled, volume, synced, hour, configGetAudioQuietStart(), configGetAudioQuietEnd());
}

bool ensureCodecProbed() {
    // Settings and playback may race to probe; publish success only after parking the bus.
    const std::lock_guard lock(s_probeMutex);
    if (s_codecPresent) {
        return true;
    }
    if (!configGetSpeakerInstalled()) {
        return false;
    }
    s_codecPresent = es8311ProbeAndMuteMic();
    if (!s_codecPresent) {
        ESP_LOGW(TAG, "ES8311 not found — audio disabled");
        paAudioPowerOff();
        i2sBusHoldOff();
    }
    return s_codecPresent;
}

void playKind(AudioMsg::Kind kind) {
    if (!configGetSpeakerInstalled() || !ensureCodecProbed()) {
        ESP_LOGD(TAG, "skip %s — audio absent", kind == AudioMsg::Kind::Tx ? "Tx" : "Rx");
        return;
    }
    if (!playbackAllowedNow(kind)) {
        ESP_LOGI(TAG, "skip %s — disabled/vol0/quiet hours", kind == AudioMsg::Kind::Tx ? "Tx" : "Rx");
        return;
    }
    ESP_LOGI(TAG, "play %s", kind == AudioMsg::Kind::Tx ? "Tx" : "Rx");
    const uint8_t vol = kind == AudioMsg::Kind::Tx ? configGetAudioTxVolume() : configGetAudioRxVolume();
    // Waveshare: PA_EN LOW + PA_CTRL HIGH before codec/I2S use.
    paAudioPowerAndAmpOn();
    delay(40);
    i2s_chan_handle_t tx = nullptr;
    if (!i2sStart(&tx)) {
        ESP_LOGW(TAG, "I2S start failed");
        paAudioPowerOff();
        i2sBusHoldOff();
        return;
    }
    if (!es8311PreparePlayback(vol)) {
        ESP_LOGW(TAG, "ES8311 playback setup failed");
        i2sStop(tx);
        paAudioPowerOff();
        i2sBusHoldOff();
        return;
    }
    delay(30);
    const float amp = static_cast<float>(vol) / 100.0f;
    playConfiguredKind(tx, kind, amp);
    // Writes return after copying into DMA, not after playback. Flush the entire ring before muting.
    constexpr uint32_t drainFrames = kTxConfig.dma_desc_num * kTxConfig.dma_frame_num;
    writeSilence(tx, (drainFrames * 1000U + kAudioSampleRateHz - 1U) / kAudioSampleRateHz);
    es8311MuteAndSleep();
    delay(4);
    paAudioPowerOff();
    i2sStop(tx);
    i2sBusHoldOff();
    ESP_LOGI(TAG, "done %s", kind == AudioMsg::Kind::Tx ? "Tx" : "Rx");
}

void audioTaskFn(void *) {
    chayaTaskWatchdogSubscribe(TAG);
    for (;;) {
        AudioMsg msg{};
        const bool hadQueuePlay = xQueueReceive(g_audioCmdQueue, &msg, pdMS_TO_TICKS(500)) == pdTRUE;
        if (hadQueuePlay) {
            playKind(msg.kind);
        }
        if (s_txPending.exchange(false, std::memory_order_acq_rel) &&
            audioShouldPlayOverflowPending(hadQueuePlay, msg.kind, AudioMsg::Kind::Tx)) {
            playKind(AudioMsg::Kind::Tx);
        }
        if (s_rxPending.exchange(false, std::memory_order_acq_rel) &&
            audioShouldPlayOverflowPending(hadQueuePlay, msg.kind, AudioMsg::Kind::Rx)) {
            playKind(AudioMsg::Kind::Rx);
        }
        chayaTaskWatchdogReset();
        logTaskStackHighWaterPeriodic(TAG, s_stackLog, 120);
    }
}

} // namespace

bool audioEnsureCodecProbed() { return ensureCodecProbed(); }

void audioInit() {
    pinMode(pins::kPaEn, OUTPUT);
    pinMode(pins::kPaCtrl, OUTPUT);
    // Codec/mic/amp: MOSFET off (PA_EN HIGH) — only real VDD cut on this board.
    paAudioPowerOff();
    i2sBusHoldOff();
    Wire.begin(pins::kI2cSda, pins::kI2cScl);
    Wire.setClock(100000);
    // Unused I2C peripherals: no VDD switches — strongest software kill.
    shtc3Sleep();
    pcf85063Stop();
    // Probe (brief rail on) only when a speaker is configured; otherwise stay dark.
    if (configGetSpeakerInstalled()) {
        if (!ensureCodecProbed()) {
            return;
        }
        ESP_LOGI(TAG, "speaker present; mic rail off after probe; amp idle");
    } else {
        s_codecPresent = false;
        ESP_LOGI(TAG, "no speaker — audio rail stays off");
    }
}

void audioStartTask() {
    const BaseType_t ok = xTaskCreatePinnedToCore(audioTaskFn, "audio", kAudioTaskStackBytes, nullptr, 3, nullptr, 1);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "audio task create failed");
        abort();
    }
}

bool audioCodecPresent() { return s_codecPresent; }

bool audioPresent() { return configGetSpeakerInstalled() && ensureCodecProbed(); }

void audioRequest(AudioMsg::Kind kind) {
    if (g_audioCmdQueue == nullptr || !configGetSpeakerInstalled()) {
        return;
    }
    AudioMsg msg{kind};
    if (xQueueSend(g_audioCmdQueue, &msg, 0) != pdTRUE) {
        std::atomic<bool> &pending = kind == AudioMsg::Kind::Tx ? s_txPending : s_rxPending;
        pending.store(true, std::memory_order_release);
        ESP_LOGD(TAG, "audio queue full — coalescing pending tone");
    }
}
