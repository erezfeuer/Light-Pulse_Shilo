#pragma once
#include "Runner.h"
#include "Storage.h"
#include "Input.h"

namespace lightpulse {
enum class Screen : uint8_t { Home, Steady, Program, Block, Review, Run, Load, Save, ConfirmLoad, ConfirmSave, Message, Help, Edit };

class Controller {
public:
    explicit Controller(ProgramStore& store) : store_(store), program_(defaultProgram()) {}
    void left(int8_t steps);
    void right(int8_t steps);
    void rightAt(int8_t steps, uint32_t nowMs);
    void back();
    void enter(uint32_t nowUs);
    void tick(uint32_t nowUs) { runner_.tick(nowUs); }
    void allOff();
    bool start(uint32_t nowUs);
    bool setProgram(const Program& p);
    bool setSteady(Levels levels);
    bool save(uint8_t slot);
    bool load(uint8_t slot);
    Levels output() const;
    void render(char (&line1)[17], char (&line2)[17], uint32_t nowUs) const;
    const Program& program() const { return program_; }
    const Runner& runner() const { return runner_; }
    Screen screen() const { return screen_; }
    bool locked() const { return screen_ == Screen::Run; }
    bool dirty() const { return dirty_; }
private:
    ProgramStore& store_;
    Program program_;
    Runner runner_;
    Levels steady_;
    bool steadyOn_ = false;
    bool dirty_ = true;
    Screen screen_ = Screen::Home;
    uint8_t selection_ = 0;
    uint8_t block_ = 0;
    uint8_t step_ = 0;
    uint8_t slot_ = 0;
    uint8_t message_ = 0;
    Screen editParent_ = Screen::Program;
    Screen reviewParent_ = Screen::Program;
    uint8_t reviewSelection_ = 0;
    uint8_t editSelection_ = 0;
    uint32_t editValue_ = 0;
    EncoderAcceleration acceleration_;
    uint8_t itemCount() const;
    void go(Screen screen);
    void beginEdit();
    void review();
    void finishEdit(bool accept);
    void editValue(int8_t steps, uint8_t multiplier = 1);
    bool editingLevel() const;
    uint8_t stepCount() const;
};
}
