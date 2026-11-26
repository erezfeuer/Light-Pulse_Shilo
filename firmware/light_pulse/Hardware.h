#pragma once
#include <Arduino.h>
#include <Controller.h>

// these source-derived assumptions must be checked against the original unit
constexpr bool kRedActiveHigh = true;
constexpr bool kWhiteActiveHigh = true;
// the operator verified opposite electrical directions for the two physical knobs
constexpr int8_t kLeftDirection = -1;
constexpr int8_t kRightDirection = 1;

void beginHardware();
void applyLight(lightpulse::Levels levels);
void pollControls(lightpulse::Controller& controller);
void updateDisplay(const lightpulse::Controller& controller, uint32_t nowUs);
void beginDiagnostics();
void pollDiagnostics(lightpulse::Controller& controller);
