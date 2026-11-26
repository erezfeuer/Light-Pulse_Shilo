#include <Arduino.h>
#include <EEPROM.h>
#include <Controller.h>
#include "Hardware.h"

class EepromBytes : public lightpulse::ByteStore {
public:
    uint8_t read(uint16_t address) const override { return EEPROM.read(address); }
    void update(uint16_t address, uint8_t value) override { EEPROM.update(address, value); }
};

EepromBytes eeprom;
lightpulse::ProgramStore programs(eeprom);
lightpulse::Controller controller(programs);

void setup() {
    beginHardware();
    beginDiagnostics();
}

void loop() {
    controller.tick(micros());
    applyLight(controller.output());
    pollControls(controller);
    controller.tick(micros());
    applyLight(controller.output());
    pollDiagnostics(controller);
    controller.tick(micros());
    applyLight(controller.output());
    updateDisplay(controller, micros());
}
