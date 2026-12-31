#include "TheOrosvilleActivity.h"

#include <GfxRenderer.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "TheOrosvilleNames.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
const char* const COMMAND_LABELS[8] = {"Warp", "Phaser", "Torpedo", "Shields", "Scan", "Map", "New", "Quit"};
}

void TheOrosvilleActivity::onEnter() {
    Activity::onEnter();
    screenW_ = renderer.getScreenWidth();
    screenH_ = renderer.getScreenHeight();
    names_ = orosville::parseNames(orosville::EMBEDDED_NAMES);
    computeLayout();
    cleanRefresh_ = true;
    startGame();
    requestUpdate();
}

void TheOrosvilleActivity::onExit() { Activity::onExit(); }

void TheOrosvilleActivity::startGame() {
    const uint32_t seed = static_cast<uint32_t>(micros()) ^ (static_cast<uint32_t>(millis()) << 11);
    game_.newGame(seed, names_);
    cleanRefresh_ = true;
    mode_ = Mode::COMMAND;
    selected_ = 0;
}

void TheOrosvilleActivity::computeLayout() {
    const int hints = UITheme::getInstance().getMetrics().buttonHintsHeight;
    const int headerH = 44;
    const int statusH = 64;
    const int logH = 84;
    const int controlsH = 150;
    const int availH = screenH_ - hints - headerH - statusH - logH - controlsH - 8;
    const int byWidth = (screenW_ - 16) / 8;
    const int byHeight = availH / 8;
    cell_ = byWidth < byHeight ? byWidth : byHeight;
    if (cell_ < 20) cell_ = 20;
    gridLeft_ = (screenW_ - cell_ * 8) / 2;
    gridTop_ = headerH;
    btnLeft_ = 8;
    btnW_ = (screenW_ - 16) / 4;
    btnH_ = 56;
    btnTop_ = screenH_ - hints - controlsH + 8;
}

int TheOrosvilleActivity::paramMin() const {
    switch (paramCommand_) {
        case WARP:
            return paramStep_ == 0 ? 0 : 1;
        case PHASER:
            return 50;
        case TORPEDO:
            return 0;
        default:
            return 0;
    }
}

int TheOrosvilleActivity::paramMax() const {
    switch (paramCommand_) {
        case WARP:
            return paramStep_ == 0 ? 7 : orosville::Game::MAX_WARP;
        case PHASER:
            return game_.energy() > 50 ? game_.energy() : 50;
        case TORPEDO:
            return 7;
        default:
            return game_.energy() + game_.shields();
    }
}

int TheOrosvilleActivity::paramStepSize() const {
    switch (paramCommand_) {
        case PHASER:
            return 50;
        case SHIELDS:
            return 100;
        default:
            return 1;
    }
}

std::string TheOrosvilleActivity::paramPrompt() const {
    char buf[64];
    switch (paramCommand_) {
        case WARP:
            if (paramStep_ == 0) {
                snprintf(buf, sizeof(buf), "Heading: %s", orosville::Game::DIR_NAMES[paramValue_]);
            } else {
                snprintf(buf, sizeof(buf), "%s: %d sectors", orosville::Game::DIR_NAMES[warpDir_], paramValue_);
            }
            break;
        case PHASER:
            snprintf(buf, sizeof(buf), "Phaser energy: %d", paramValue_);
            break;
        case TORPEDO:
            snprintf(buf, sizeof(buf), "Torpedo heading: %s", orosville::Game::DIR_NAMES[paramValue_]);
            break;
        default:
            snprintf(buf, sizeof(buf), "Shields: %d", paramValue_);
            break;
    }
    return buf;
}

void TheOrosvilleActivity::beginCommand(int command) {
    switch (command) {
        case WARP:
            paramCommand_ = WARP;
            paramStep_ = 0;
            paramValue_ = 0;
            mode_ = Mode::PARAM;
            break;
        case PHASER:
            paramCommand_ = PHASER;
            paramStep_ = 0;
            paramValue_ = game_.energy() < 250 ? game_.energy() : 250;
            if (paramValue_ < 50) paramValue_ = 50;
            mode_ = Mode::PARAM;
            break;
        case TORPEDO:
            paramCommand_ = TORPEDO;
            paramStep_ = 0;
            paramValue_ = 0;
            mode_ = Mode::PARAM;
            break;
        case SHIELDS:
            paramCommand_ = SHIELDS;
            paramStep_ = 0;
            paramValue_ = game_.shields();
            mode_ = Mode::PARAM;
            break;
        case SCAN:
            game_.scan();
            break;
        case MAP:
            mode_ = Mode::MAP;
            break;
        case NEWGAME:
            startGame();
            break;
        default:
            finish();
            return;
    }
    requestUpdate();
}

void TheOrosvilleActivity::adjustParam(int direction) {
    const int step = paramStepSize();
    int value = paramValue_ + direction * step;
    const int lo = paramMin();
    const int hi = paramMax();
    const bool wrap = paramCommand_ == TORPEDO || (paramCommand_ == WARP && paramStep_ == 0);
    if (value < lo) value = wrap ? hi : lo;
    if (value > hi) value = wrap ? lo : hi;
    paramValue_ = value;
}

void TheOrosvilleActivity::confirmParam() {
    switch (paramCommand_) {
        case WARP:
            if (paramStep_ == 0) {
                warpDir_ = paramValue_;
                paramStep_ = 1;
                paramValue_ = 1;
                return;
            }
            game_.warp(warpDir_, paramValue_);
            break;
        case PHASER:
            game_.phasers(paramValue_);
            break;
        case TORPEDO:
            game_.torpedo(paramValue_);
            break;
        default:
            game_.setShields(paramValue_);
            break;
    }
    mode_ = game_.status() == orosville::Status::Playing ? Mode::COMMAND : Mode::END;
}

bool TheOrosvilleActivity::tapButton(int tx, int ty, int count, int cols, int yOffset, int& index) const {
    for (int i = 0; i < count; i++) {
        const int x = btnLeft_ + (i % cols) * btnW_;
        const int y = btnTop_ + yOffset + (i / cols) * (btnH_ + 6);
        if (tx >= x && tx < x + btnW_ && ty >= y && ty < y + btnH_) {
            index = i;
            return true;
        }
    }
    return false;
}

bool TheOrosvilleActivity::tapGrid(int tx, int ty, int& dir, int& dist) const {
    if (tx < gridLeft_ || ty < gridTop_ || tx >= gridLeft_ + cell_ * 8 || ty >= gridTop_ + cell_ * 8) return false;
    const int cx = (tx - gridLeft_) / cell_;
    const int cy = (ty - gridTop_) / cell_;
    const int dx = cx - game_.sectorX();
    const int dy = cy - game_.sectorY();
    if (dx == 0 && dy == 0) return false;
    const int ax = dx < 0 ? -dx : dx;
    const int ay = dy < 0 ? -dy : dy;
    const bool vertical = ax * 2 < ay;
    const bool horizontal = ay * 2 < ax;
    if (vertical) {
        dir = dy < 0 ? 0 : 4;
        dist = ay;
    } else if (horizontal) {
        dir = dx > 0 ? 2 : 6;
        dist = ax;
    } else {
        if (dx > 0) dir = dy < 0 ? 1 : 3;
        else dir = dy < 0 ? 7 : 5;
        dist = ax > ay ? ax : ay;
    }
    if (dist < 1) dist = 1;
    if (dist > orosville::Game::MAX_WARP) dist = orosville::Game::MAX_WARP;
    return true;
}

void TheOrosvilleActivity::handleCommand() {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
        finish();
        return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Up) ||
        mappedInput.wasPressed(MappedInputManager::Button::Left)) {
        selected_ = (selected_ + COMMAND_COUNT - 1) % COMMAND_COUNT;
        requestUpdate();
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Down) ||
               mappedInput.wasPressed(MappedInputManager::Button::Right)) {
        selected_ = (selected_ + 1) % COMMAND_COUNT;
        requestUpdate();
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Confirm) ||
               mappedInput.wasPressed(MappedInputManager::Button::Power)) {
        beginCommand(selected_);
        if (game_.status() != orosville::Status::Playing) mode_ = Mode::END;
    }
    int tx = 0;
    int ty = 0;
    int index = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
        int dir = 0;
        int dist = 0;
        if (tapButton(tx, ty, COMMAND_COUNT, 4, 0, index)) {
            selected_ = index;
            beginCommand(index);
        } else if (tapGrid(tx, ty, dir, dist)) {
            paramCommand_ = WARP;
            paramStep_ = 1;
            warpDir_ = dir;
            paramValue_ = dist;
            mode_ = Mode::PARAM;
            requestUpdate();
        }
    }
}

void TheOrosvilleActivity::handleParam() {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
        mode_ = Mode::COMMAND;
        requestUpdate();
        return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Up) ||
        mappedInput.wasPressed(MappedInputManager::Button::Left)) {
        adjustParam(-1);
        requestUpdate();
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Down) ||
               mappedInput.wasPressed(MappedInputManager::Button::Right)) {
        adjustParam(1);
        requestUpdate();
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Confirm) ||
               mappedInput.wasPressed(MappedInputManager::Button::Power)) {
        confirmParam();
        requestUpdate();
    }
    int tx = 0;
    int ty = 0;
    int index = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
        int dir = 0;
        int dist = 0;
        if (tapButton(tx, ty, 4, 4, 40, index)) {
            if (index == 0) adjustParam(-1);
            if (index == 1) adjustParam(1);
            if (index == 2) confirmParam();
            if (index == 3) mode_ = Mode::COMMAND;
            requestUpdate();
        } else if (tapGrid(tx, ty, dir, dist)) {
            if (paramCommand_ == WARP) {
                warpDir_ = dir;
                paramStep_ = 1;
                paramValue_ = dist;
                requestUpdate();
            } else if (paramCommand_ == TORPEDO) {
                paramValue_ = dir;
                requestUpdate();
            }
        }
    }
}

void TheOrosvilleActivity::handleEnd() {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
        finish();
        return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Confirm) ||
        mappedInput.wasPressed(MappedInputManager::Button::Power)) {
        startGame();
        requestUpdate();
        return;
    }
    int tx = 0;
    int ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty)) {
        const int top = screenH_ * 2 / 3;
        const int w = (screenW_ - 24) / 2;
        if (ty >= top && ty < top + btnH_) {
            if (tx >= 8 && tx < 8 + w) {
                startGame();
                requestUpdate();
            } else if (tx >= 16 + w && tx < 16 + 2 * w) {
                finish();
            }
        }
    }
}

void TheOrosvilleActivity::loop() {
    if (mappedInput.wasBackGesture()) {
        if (mode_ == Mode::PARAM || mode_ == Mode::MAP) {
            mode_ = Mode::COMMAND;
            requestUpdate();
        } else {
            finish();
        }
        return;
    }
    switch (mode_) {
        case Mode::COMMAND:
            handleCommand();
            break;
        case Mode::PARAM:
            handleParam();
            break;
        case Mode::MAP: {
            int tx = 0;
            int ty = 0;
            if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
                mappedInput.wasPressed(MappedInputManager::Button::Confirm) ||
                mappedInput.wasPressed(MappedInputManager::Button::Power) || mappedInput.wasScreenTapped(tx, ty)) {
                mode_ = Mode::COMMAND;
                requestUpdate();
            }
            break;
        }
        case Mode::END:
            handleEnd();
            break;
    }
    if (mode_ == Mode::COMMAND && game_.status() != orosville::Status::Playing) {
        mode_ = Mode::END;
        requestUpdate();
    }
}

void TheOrosvilleActivity::drawButton(int x, int y, int w, int h, const char* label, bool selected) const {
    if (selected) {
        renderer.fillRoundedRect(x, y, w, h, 8, Color::Black);
    } else {
        renderer.drawRoundedRect(x, y, w, h, 2, 8, true);
    }
    const int tw = renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD);
    const int th = renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawText(UI_10_FONT_ID, x + (w - tw) / 2, y + (h - th) / 2, label, !selected, EpdFontFamily::BOLD);
}

void TheOrosvilleActivity::drawHeader() const {
    char buf[96];
    const int days10 = game_.timeLeft();
    snprintf(buf, sizeof(buf), "%s  -  %d.%d days", game_.names().ship.c_str(), days10 / 10, days10 % 10);
    renderer.drawCenteredText(UI_10_FONT_ID, 8, buf, true, EpdFontFamily::BOLD);
}

void TheOrosvilleActivity::drawRocket(int px, int py) const {
    const int c = cell_;
    const int cx = px + c / 2;
    const int noseH = c * 3 / 10;
    const int bodyW = c * 3 / 10;
    const int top = py + c / 8;
    for (int i = 0; i < noseH; i++) {
        const int w = 2 + (bodyW - 2) * i / noseH;
        renderer.fillRect(cx - w / 2, top + i, w, 1, false);
    }
    const int bodyTop = top + noseH;
    const int bodyH = c * 4 / 10;
    renderer.fillRect(cx - bodyW / 2, bodyTop, bodyW, bodyH, false);
    const int windowD = bodyW / 2;
    renderer.fillRect(cx - windowD / 2, bodyTop + bodyH / 5, windowD, windowD, true);
    const int finH = c / 4;
    for (int i = 0; i < finH; i++) {
        const int out = bodyW / 2 + (i * c / 8) / finH;
        renderer.fillRect(cx - out - 1, bodyTop + bodyH - finH + i, out - bodyW / 2 + 2, 1, false);
        renderer.fillRect(cx + bodyW / 2 - 1, bodyTop + bodyH - finH + i, out - bodyW / 2 + 2, 1, false);
    }
    const int flameTop = bodyTop + bodyH;
    for (int i = 0; i < c / 6; i++) {
        const int w = bodyW / 2 - (bodyW / 2) * i / (c / 6);
        renderer.fillRect(cx - w / 2, flameTop + i, w > 1 ? w : 1, 1, false);
    }
}

void TheOrosvilleActivity::drawFoot(int px, int py) const {
    const int c = cell_;
    const int hx = px + c / 2;
    const int hy = py + c * 82 / 100;
    const int tipX[3] = {px + c * 12 / 100, px + c / 2, px + c * 88 / 100};
    const int tipY[3] = {py + c * 20 / 100, py + c * 8 / 100, py + c * 20 / 100};
    const int w0 = c * 18 / 100;
    const int steps = c;
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i <= steps; i++) {
            const int x = hx + (tipX[k] - hx) * i / steps;
            const int y = hy + (tipY[k] - hy) * i / steps;
            int w = w0 - w0 * i / steps;
            if (w < 2) w = 2;
            renderer.fillRect(x - w / 2, y - w / 2, w, w, true);
        }
    }
    const int r = c / 5;
    renderer.fillRect(hx - r / 2, hy - r / 2, r, r, true);
    renderer.fillRect(hx - 2, py + c * 72 / 100 - 2, 4, 4, false);
}

void TheOrosvilleActivity::drawBase(int px, int py) const {
    const int c = cell_;
    const int cx = px + c / 2;
    const int cy = py + c / 2;
    const int hub = c * 3 / 10;
    renderer.fillRect(cx - hub / 2, cy - hub / 2, hub, hub, true);
    renderer.fillRect(cx - hub / 6, cy - hub / 6, hub / 3, hub / 3, false);
    const int barH = c / 12 > 2 ? c / 12 : 2;
    renderer.fillRect(px + c * 12 / 100, cy - barH / 2, c * 76 / 100, barH, true);
    const int panelW = c * 18 / 100;
    const int panelH = c * 46 / 100;
    renderer.drawRect(px + c * 6 / 100, cy - panelH / 2, panelW, panelH, true);
    renderer.drawRect(px + c - c * 6 / 100 - panelW, cy - panelH / 2, panelW, panelH, true);
    renderer.fillRect(cx - barH / 2, py + c * 10 / 100, barH, c * 30 / 100, true);
    renderer.fillRect(cx - barH / 2, cy + hub / 2, barH, c * 22 / 100, true);
}

void TheOrosvilleActivity::drawStarIcon(int cx, int cy, int r, bool black) const {
    int t = r / 4;
    if (t < 2) t = 2;
    renderer.fillRect(cx - t / 2, cy - r, t, 2 * r + 1, black);
    renderer.fillRect(cx - r, cy - t / 2, 2 * r + 1, t, black);
    const int d = r * 7 / 10;
    for (int i = -d; i <= d; i++) {
        renderer.fillRect(cx + i - 1, cy + i - 1, 2, 2, black);
        renderer.fillRect(cx + i - 1, cy - i - 1, 2, 2, black);
    }
    renderer.fillRect(cx - t, cy - t, 2 * t, 2 * t, black);
}

void TheOrosvilleActivity::drawMiniFoot(int cx, int cy, int s, bool black) const {
    const int hx = cx;
    const int hy = cy + s * 4 / 10;
    const int tipX[3] = {cx - s * 45 / 100, cx, cx + s * 45 / 100};
    const int tipY[3] = {cy - s * 35 / 100, cy - s / 2, cy - s * 35 / 100};
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i <= s; i++) {
            const int x = hx + (tipX[k] - hx) * i / s;
            const int y = hy + (tipY[k] - hy) * i / s;
            int w = s / 4 - (s / 4) * i / s;
            if (w < 2) w = 2;
            renderer.fillRect(x - w / 2, y - w / 2, w, w, black);
        }
    }
    renderer.fillRect(hx - 2, hy - 2, 5, 5, black);
}

void TheOrosvilleActivity::drawMiniBase(int cx, int cy, int s, bool black) const {
    const int hub = s * 3 / 10 > 3 ? s * 3 / 10 : 3;
    renderer.fillRect(cx - hub / 2, cy - hub / 2, hub, hub, black);
    renderer.fillRect(cx - s / 2, cy, s, 2, black);
    renderer.drawRect(cx - s / 2, cy - s * 3 / 10, s / 5 + 1, s * 6 / 10, black);
    renderer.drawRect(cx + s / 2 - s / 5, cy - s * 3 / 10, s / 5 + 1, s * 6 / 10, black);
}

void TheOrosvilleActivity::drawGrid() const {
    renderer.drawRect(gridLeft_ - 1, gridTop_ - 1, cell_ * 8 + 2, cell_ * 8 + 2, true);
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            const char c = game_.sectorAt(x, y);
            const int px = gridLeft_ + x * cell_;
            const int py = gridTop_ + y * cell_;
            if (c == '.') {
                renderer.fillRect(px + cell_ / 2 - 1, py + cell_ / 2 - 1, 3, 3, true);
                continue;
            }
            if (c == 'H') {
                drawFoot(px, py);
                continue;
            }
            if (c == 'B') {
                drawBase(px, py);
                continue;
            }
            if (c == '*') {
                drawStarIcon(px + cell_ / 2, py + cell_ / 2, cell_ * 3 / 10, true);
                continue;
            }
            char label[2] = {c, 0};
            const bool inv = c == 'E';
            if (inv) {
                renderer.fillRect(px + 1, py + 1, cell_ - 2, cell_ - 2, true);
                drawRocket(px, py);
                continue;
            }
            const int tw = renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD);
            renderer.drawText(UI_10_FONT_ID, px + (cell_ - tw) / 2, py + (cell_ - lineH) / 2, label, !inv,
                              EpdFontFamily::BOLD);
        }
    }
}

void TheOrosvilleActivity::drawStatus() const {
    char buf[96];
    const int y = gridTop_ + cell_ * 8 + 8;
    snprintf(buf, sizeof(buf), "Quadrant %d-%d%s", game_.quadX() + 1, game_.quadY() + 1,
             game_.docked() ? "  [DOCKED]" : "");
    renderer.drawText(UI_10_FONT_ID, 8, y, buf, true, EpdFontFamily::BOLD);
    snprintf(buf, sizeof(buf), "En %d  Sh %d  Tp %d  %s %d/%d", game_.energy(), game_.shields(), game_.torpedoes(),
             game_.names().enemy.c_str(), game_.hostilesLeft(), game_.totalHostiles());
    renderer.drawText(UI_10_FONT_ID, 8, y + renderer.getLineHeight(UI_10_FONT_ID) + 2, buf, true);
}

void TheOrosvilleActivity::drawLog() const {
    const auto& log = game_.log();
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    const int y0 = gridTop_ + cell_ * 8 + 8 + 2 * (lineH + 2) + 6;
    const int shown = 3;
    const int start = static_cast<int>(log.size()) > shown ? static_cast<int>(log.size()) - shown : 0;
    int row = 0;
    for (int i = start; i < static_cast<int>(log.size()); i++, row++) {
        std::string line = log[i];
        while (line.size() > 1 && renderer.getTextWidth(UI_10_FONT_ID, line.c_str()) > screenW_ - 16) {
            line.pop_back();
        }
        renderer.drawText(UI_10_FONT_ID, 8, y0 + row * (lineH + 2), line.c_str(), true);
    }
}

void TheOrosvilleActivity::drawControls() const {
    if (mode_ == Mode::PARAM) {
        const std::string prompt = paramPrompt();
        renderer.drawCenteredText(UI_12_FONT_ID, btnTop_ - 2, prompt.c_str(), true, EpdFontFamily::BOLD);
        const char* labels[4] = {"-", "+", "OK", "Cancel"};
        for (int i = 0; i < 4; i++) {
            drawButton(btnLeft_ + i * btnW_ + 2, btnTop_ + 40, btnW_ - 4, btnH_, labels[i], i == 2);
        }
        return;
    }
    for (int i = 0; i < COMMAND_COUNT; i++) {
        const int x = btnLeft_ + (i % 4) * btnW_ + 2;
        const int y = btnTop_ + (i / 4) * (btnH_ + 6);
        drawButton(x, y, btnW_ - 4, btnH_, COMMAND_LABELS[i], i == selected_);
    }
}

void TheOrosvilleActivity::drawMap() const {
    renderer.drawCenteredText(UI_12_FONT_ID, 12, "Galactic Map", true, EpdFontFamily::BOLD);
    const int size = (screenW_ - 16) / 8;
    const int left = (screenW_ - size * 8) / 2;
    const int top = 60;
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            const int px = left + x * size;
            const int py = top + y * size;
            const bool here = x == game_.quadX() && y == game_.quadY();
            if (here) {
                renderer.fillRect(px, py, size, size, true);
            } else {
                renderer.drawRect(px, py, size, size, true);
            }
            if (!game_.known(x, y)) {
                const int tw = renderer.getTextWidth(UI_10_FONT_ID, "?");
                renderer.drawText(UI_10_FONT_ID, px + (size - tw) / 2, py + (size - lineH) / 2, "?", !here);
                continue;
            }
            const int code = game_.galaxyCode(x, y);
            const int counts[2] = {code / 100, (code / 10) % 10};
            const int rowH = size / 2;
            for (int k = 0; k < 2; k++) {
                if (counts[k] == 0) continue;
                const int iy = py + rowH * k + rowH / 2 + 1;
                const int ix = px + size / 4;
                if (k == 0) drawMiniFoot(ix, iy, rowH - 4, !here);
                if (k == 1) drawMiniBase(ix, iy, rowH - 4, !here);
                char buf[8];
                snprintf(buf, sizeof(buf), "%d", counts[k]);
                renderer.drawText(UI_10_FONT_ID, px + size / 2 + 2, iy - lineH / 2, buf, !here);
            }
        }
    }
    const int y = top + size * 8 + 14;
    renderer.drawText(UI_10_FONT_ID, 8, y, "Top: Krill. Bottom: base. ? = unscanned.", true);
    renderer.drawText(UI_10_FONT_ID, 8, y + lineH + 4, "Scan reveals neighboring quadrants.", true);
    drawButton(screenW_ / 4, y + 2 * lineH + 24, screenW_ / 2, btnH_, "Close", true);
}

void TheOrosvilleActivity::drawEnd() const {
    const char* title = "";
    switch (game_.status()) {
        case orosville::Status::Won:
            title = "Quadrant secured";
            break;
        case orosville::Status::LostTime:
            title = "Out of time";
            break;
        case orosville::Status::LostDestroyed:
            title = "Ship destroyed";
            break;
        default:
            title = "Stranded";
            break;
    }
    renderer.drawCenteredText(UI_12_FONT_ID, screenH_ / 3, title, true, EpdFontFamily::BOLD);
    char buf[96];
    snprintf(buf, sizeof(buf), "%s remaining: %d of %d", game_.names().enemy.c_str(), game_.hostilesLeft(),
             game_.totalHostiles());
    renderer.drawCenteredText(UI_10_FONT_ID, screenH_ / 3 + 48, buf, true);
    const auto& log = game_.log();
    if (!log.empty()) renderer.drawCenteredText(UI_10_FONT_ID, screenH_ / 3 + 84, log.back().c_str(), true);
    const int top = screenH_ * 2 / 3;
    const int w = (screenW_ - 24) / 2;
    drawButton(8, top, w, btnH_, "New game", true);
    drawButton(16 + w, top, w, btnH_, "Exit", false);
}

void TheOrosvilleActivity::render(RenderLock&&) {
    renderer.clearScreen();
    if (mode_ == Mode::MAP) {
        drawMap();
        GUI.drawButtonHints(renderer, "Back", "Close", "", "");
    } else if (mode_ == Mode::END) {
        drawEnd();
        GUI.drawButtonHints(renderer, "Exit", "New game", "", "");
    } else {
        drawHeader();
        drawGrid();
        drawStatus();
        drawLog();
        drawControls();
        if (mode_ == Mode::PARAM) {
            GUI.drawButtonHints(renderer, "Cancel", "OK", "Less", "More");
        } else {
            GUI.drawButtonHints(renderer, "Exit", "Select", "Prev", "Next");
        }
    }
    const bool modeChanged = mode_ != lastDrawnMode_ && (mode_ == Mode::MAP || mode_ == Mode::END ||
                                                         lastDrawnMode_ == Mode::MAP || lastDrawnMode_ == Mode::END);
    lastDrawnMode_ = mode_;
    renderer.displayBuffer(cleanRefresh_ || modeChanged ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
    cleanRefresh_ = false;
}
