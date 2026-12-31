#pragma once

#include <string>

#include "TheOrvilleGame.h"
#include "activities/Activity.h"

class TheOrvilleActivity final : public Activity {
public:
    explicit TheOrvilleActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
        : Activity("TheOrville", renderer, mappedInput) {}

    void onEnter() override;
    void onExit() override;
    void loop() override;
    bool skipLoopDelay() override { return false; }
    void render(RenderLock&&) override;

private:
    enum class Mode { COMMAND, PARAM, MAP, END };
    enum Command { WARP, PHASER, TORPEDO, SHIELDS, SCAN, MAP, NEWGAME, QUIT, COMMAND_COUNT };

    orosville::Game game_;
    orosville::Names names_;
    Mode mode_ = Mode::COMMAND;
    bool cleanRefresh_ = true;
    int mapSelX_ = -1;
    int mapSelY_ = -1;
    Mode lastDrawnMode_ = Mode::COMMAND;
    int selected_ = 0;
    int paramCommand_ = 0;
    int paramStep_ = 0;
    int paramValue_ = 0;
    int warpDir_ = 0;
    int screenW_ = 0;
    int screenH_ = 0;
    int gridTop_ = 0;
    int cell_ = 0;
    int gridLeft_ = 0;
    int btnTop_ = 0;
    int btnW_ = 0;
    int btnH_ = 0;
    int btnLeft_ = 0;

    void startGame();
    void computeLayout();
    void beginCommand(int command);
    void adjustParam(int direction);
    void confirmParam();
    int paramMin() const;
    int paramMax() const;
    int paramStepSize() const;
    std::string paramPrompt() const;
    bool tapGrid(int tx, int ty, int& dir, int& dist) const;
    void handleCommand();
    void handleParam();
    void handleMap();
    void handleEnd();
    bool tapButton(int tx, int ty, int count, int cols, int yOffset, int& index) const;
    void drawButton(int x, int y, int w, int h, const char* label, bool selected) const;
    void drawHeader() const;
    void drawRocket(int px, int py) const;
    void drawFoot(int px, int py) const;
    void drawBase(int px, int py) const;
    void drawStarIcon(int cx, int cy, int r, bool black) const;
    void drawMiniFoot(int cx, int cy, int s, bool black) const;
    void drawMiniBase(int cx, int cy, int s, bool black) const;
    void drawMarker(int cx, int cy) const;
    void drawGrid() const;
    void drawStatus() const;
    void drawLog() const;
    void drawControls() const;
    void drawMap() const;
    void drawEnd() const;
};
