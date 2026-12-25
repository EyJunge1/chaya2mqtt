#include "tls/tls_bundle_setup.hpp"

#include "tls/tls_bundle.hpp"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <esp_crt_bundle.h>

static SemaphoreHandle_t s_caBundleMutex = nullptr;
static bool s_caBundleInstalled = false;

void chayaTlsInfraInit() {
    if (s_caBundleMutex != nullptr) {
        return;
    }
    s_caBundleMutex = xSemaphoreCreateMutex();
    if (s_caBundleMutex == nullptr) {
        abort();
    }
}

bool chayaTlsEnsureCaBundleInstalled() {
    // Only asyncInfraInit creates the mutex, before MQTT and OTA tasks start.
    if (s_caBundleMutex == nullptr || xSemaphoreTake(s_caBundleMutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }
    if (s_caBundleInstalled) {
        xSemaphoreGive(s_caBundleMutex);
        return true;
    }
    // OTA clients use useBuiltinCACertBundle() to attach without resetting this shared bundle.
    const size_t bundleLen = static_cast<size_t>(x509_crt_bundle_end - x509_crt_bundle_start);
    const bool ok = esp_crt_bundle_set(x509_crt_bundle_start, bundleLen) == ESP_OK;
    if (ok) {
        s_caBundleInstalled = true;
    }
    xSemaphoreGive(s_caBundleMutex);
    return ok;
}
