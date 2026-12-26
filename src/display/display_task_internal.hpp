#pragma once

#include "async/event_types.hpp"
#include "display_link_pure.hpp"

#include <cstdint>

#include <freertos/FreeRTOS.h>

/** Payload bit: skip EPD refresh when NVS view already matches the target. */
inline constexpr uint32_t kDrawOnlyIfViewChanged = 1U;

bool displayPostMsg(DisplayMsg::Cmd cmd, uint32_t payload, TickType_t waitTicks);
bool displayPostHeartRedraw(TickType_t waitTicks);
/** Boot/view transition heart: posts DrawHeart with kDrawOnlyIfViewChanged and marks queued. */
bool displayPostHeartBootIfChanged(TickType_t waitTicks);

void displayTaskSetDesiredHeartIcon(DisplayHeartIcon icon);
DisplayHeartIcon displayTaskDesiredHeartIcon();

bool displaySplashCurrent();
void displayTaskDrainDrawIdleSem();
void displayTaskSetSplashDrawPending(bool pending);
bool displayTaskWaitDrawIdle(uint32_t timeoutMs);
bool displayTaskDrawPowerOffAndWait(uint32_t timeoutMs);
void displayTaskClearPowerOffPending();

/** Create sync primitives and pin the display FreeRTOS task (aborts on failure). */
void displayTaskStart();
