#pragma once

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace orosville {

struct Names {
    std::string ship = "Pathfinder";
    std::string captain = "Captain";
    std::string helm = "Helm";
    std::string tactical = "Tactical";
    std::string science = "Science";
    std::string engineer = "Engineering";
    std::string enemy = "Raider";
    std::string base = "Starbase";
};

inline std::string trimmed(const std::string& s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
    return s.substr(a, b - a);
}

inline Names parseNames(const std::string& text) {
    Names n;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trimmed(line.substr(0, eq));
        std::string value = trimmed(line.substr(eq + 1));
        if (value.empty()) continue;
        if (value.size() > 24) value.resize(24);
        if (key == "ship") n.ship = value;
        else if (key == "captain") n.captain = value;
        else if (key == "helm") n.helm = value;
        else if (key == "tactical") n.tactical = value;
        else if (key == "science") n.science = value;
        else if (key == "engineer") n.engineer = value;
        else if (key == "enemy") n.enemy = value;
        else if (key == "base") n.base = value;
    }
    return n;
}

class Rng {
public:
    void seed(uint32_t s) { state_ = s ? s : 0x9E3779B9u; }
    uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    int range(int n) { return static_cast<int>(next() % static_cast<uint32_t>(n)); }
    float unit() { return static_cast<float>(next() & 0xFFFFu) / 65536.0f; }

private:
    uint32_t state_ = 0x9E3779B9u;
};

enum class Status { Playing, Won, LostTime, LostDestroyed, LostStranded };

class Game {
public:
    static constexpr int N = 8;
    static constexpr int MAX_ENEMIES = 3;
    static constexpr int MAX_ENERGY = 5000;
    static constexpr int MAX_TORPEDOES = 10;
    static constexpr int MAX_WARP = 24;
    static constexpr int START_SHIELDS = 500;
    static constexpr int LOG_LINES = 8;

    struct Enemy {
        int x;
        int y;
        int energy;
    };

    static const int DX[8];
    static const int DY[8];
    static const char* const DIR_NAMES[8];

    void newGame(uint32_t seed, const Names& names) {
        names_ = names;
        rng_.seed(seed);
        log_.clear();
        status_ = Status::Playing;
        docked_ = false;
        hostilesLeft_ = 0;
        basesLeft_ = 0;
        for (int y = 0; y < N; y++) {
            for (int x = 0; x < N; x++) {
                known_[y][x] = false;
                int h = 0;
                const float r = rng_.unit();
                if (r > 0.985f) h = 3;
                else if (r > 0.95f) h = 2;
                else if (r > 0.85f) h = 1;
                int b = rng_.unit() > 0.88f ? 1 : 0;
                int s = 1 + rng_.range(7);
                galaxy_[y][x] = h * 100 + b * 10 + s;
                hostilesLeft_ += h;
                basesLeft_ += b;
            }
        }
        while (hostilesLeft_ < 10) {
            const int x = rng_.range(N);
            const int y = rng_.range(N);
            if (galaxy_[y][x] / 100 < MAX_ENEMIES) {
                galaxy_[y][x] += 100;
                hostilesLeft_++;
            }
        }
        while (basesLeft_ < 4) {
            const int x = rng_.range(N);
            const int y = rng_.range(N);
            if ((galaxy_[y][x] / 10) % 10 == 0) {
                galaxy_[y][x] += 10;
                basesLeft_++;
            }
        }
        totalHostiles_ = hostilesLeft_;
        timeLeft_ = 10 * (14 + hostilesLeft_);
        energy_ = MAX_ENERGY - START_SHIELDS;
        shields_ = START_SHIELDS;
        torpedoes_ = MAX_TORPEDOES;
        qx_ = rng_.range(N);
        qy_ = rng_.range(N);
        sx_ = rng_.range(N);
        sy_ = rng_.range(N);
        enterQuadrant();
        say("%s: %d %s vessels, %d days.", names_.captain.c_str(), hostilesLeft_, names_.enemy.c_str(),
            timeLeft_ / 10);
        announceContacts();
        checkDock();
    }

    bool warp(int dir, int dist) {
        if (status_ != Status::Playing) return false;
        dir = ((dir % 8) + 8) % 8;
        dist = std::max(1, std::min(MAX_WARP, dist));
        if (dist * 10 > energy_) {
            say("%s: Not enough energy for that jump.", names_.engineer.c_str());
            return false;
        }
        int gx = qx_ * N + sx_;
        int gy = qy_ * N + sy_;
        const int startQx = qx_;
        const int startQy = qy_;
        sector_[sy_][sx_] = '.';
        int steps = 0;
        for (int i = 0; i < dist; i++) {
            const int nx = gx + DX[dir];
            const int ny = gy + DY[dir];
            if (nx < 0 || ny < 0 || nx >= N * N || ny >= N * N) {
                say("%s: Galactic barrier ahead.", names_.helm.c_str());
                break;
            }
            if (nx / N == startQx && ny / N == startQy && sector_[ny % N][nx % N] != '.') {
                say("%s: Course blocked.", names_.helm.c_str());
                break;
            }
            gx = nx;
            gy = ny;
            steps++;
        }
        if (steps == 0) {
            sector_[sy_][sx_] = 'E';
            return false;
        }
        energy_ -= steps * 10;
        timeLeft_ -= steps;
        qx_ = gx / N;
        qy_ = gy / N;
        sx_ = gx % N;
        sy_ = gy % N;
        if (qx_ != startQx || qy_ != startQy) {
            enterQuadrant();
            say("%s: Entering quadrant %d-%d.", names_.helm.c_str(), qx_ + 1, qy_ + 1);
            announceContacts();
        } else {
            sector_[sy_][sx_] = 'E';
            say("%s: Moved %d sectors.", names_.helm.c_str(), steps);
        }
        afterAction();
        return true;
    }

    int quadrantSteps(int tqx, int tqy) const {
        const int dx = tqx * N + N / 2 - (qx_ * N + sx_);
        const int dy = tqy * N + N / 2 - (qy_ * N + sy_);
        const int ax = dx < 0 ? -dx : dx;
        const int ay = dy < 0 ? -dy : dy;
        return ax > ay ? ax : ay;
    }

    bool warpToQuadrant(int tqx, int tqy) {
        if (status_ != Status::Playing) return false;
        if (tqx < 0 || tqy < 0 || tqx >= N || tqy >= N || (tqx == qx_ && tqy == qy_)) return false;
        const int steps = quadrantSteps(tqx, tqy);
        if (steps * 10 > energy_) {
            say("%s: Not enough energy for that jump.", names_.engineer.c_str());
            return false;
        }
        energy_ -= steps * 10;
        timeLeft_ -= steps;
        qx_ = tqx;
        qy_ = tqy;
        sx_ = N / 2;
        sy_ = N / 2;
        enterQuadrant();
        say("%s: Entering quadrant %d-%d.", names_.helm.c_str(), qx_ + 1, qy_ + 1);
        announceContacts();
        afterAction();
        return true;
    }

    bool phasers(int amount) {
        if (status_ != Status::Playing) return false;
        if (enemyCount_ == 0) {
            say("%s: No hostiles in this quadrant.", names_.tactical.c_str());
            return false;
        }
        amount = std::min(amount, energy_);
        if (amount <= 0) {
            say("%s: No energy to fire.", names_.tactical.c_str());
            return false;
        }
        energy_ -= amount;
        const int share = amount / enemyCount_;
        for (int i = enemyCount_ - 1; i >= 0; i--) {
            const float d = distanceTo(enemies_[i]);
            const int hit = static_cast<int>(static_cast<float>(share) / d * (2.0f + rng_.unit()));
            if (hit * 100 <= enemies_[i].energy * 15) {
                say("%s: Glancing hit, no damage.", names_.tactical.c_str());
                continue;
            }
            enemies_[i].energy -= hit;
            if (enemies_[i].energy <= 0) {
                destroyEnemy(i);
                say("%s: %s destroyed!", names_.tactical.c_str(), names_.enemy.c_str());
            } else {
                say("%s: Hit for %d, %d left.", names_.tactical.c_str(), hit, enemies_[i].energy);
            }
        }
        afterAction();
        return true;
    }

    bool torpedo(int dir) {
        if (status_ != Status::Playing) return false;
        dir = ((dir % 8) + 8) % 8;
        if (torpedoes_ <= 0) {
            say("%s: Out of torpedoes.", names_.tactical.c_str());
            return false;
        }
        torpedoes_--;
        int x = sx_;
        int y = sy_;
        bool resolved = false;
        for (int i = 0; i < N && !resolved; i++) {
            x += DX[dir];
            y += DY[dir];
            if (x < 0 || y < 0 || x >= N || y >= N) break;
            const char c = sector_[y][x];
            if (c == 'H') {
                for (int e = 0; e < enemyCount_; e++) {
                    if (enemies_[e].x == x && enemies_[e].y == y) {
                        destroyEnemy(e);
                        break;
                    }
                }
                say("%s: Direct hit, %s destroyed!", names_.tactical.c_str(), names_.enemy.c_str());
                resolved = true;
            } else if (c == 'B') {
                sector_[y][x] = '.';
                galaxy_[qy_][qx_] -= 10;
                basesLeft_--;
                say("%s: %s was FRIENDLY. You destroyed it!", names_.tactical.c_str(), names_.base.c_str());
                resolved = true;
            } else if (c == '*') {
                say("%s: Torpedo absorbed by a star.", names_.tactical.c_str());
                resolved = true;
            }
        }
        if (!resolved) say("%s: Torpedo missed.", names_.tactical.c_str());
        afterAction();
        return true;
    }

    void setShields(int value) {
        if (status_ != Status::Playing) return;
        const int total = energy_ + shields_;
        value = std::max(0, std::min(total, value));
        energy_ = total - value;
        shields_ = value;
        say("%s: Shields at %d.", names_.engineer.c_str(), shields_);
    }

    void scan() {
        if (status_ != Status::Playing) return;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                const int x = qx_ + dx;
                const int y = qy_ + dy;
                if (x >= 0 && y >= 0 && x < N && y < N) known_[y][x] = true;
            }
        }
        say("%s: Long-range scan complete.", names_.science.c_str());
    }

    char sectorAt(int x, int y) const { return sector_[y][x]; }
    bool known(int x, int y) const { return known_[y][x]; }
    int galaxyCode(int x, int y) const { return galaxy_[y][x]; }
    int quadX() const { return qx_; }
    int quadY() const { return qy_; }
    int sectorX() const { return sx_; }
    int sectorY() const { return sy_; }
    int energy() const { return energy_; }
    int shields() const { return shields_; }
    int torpedoes() const { return torpedoes_; }
    int timeLeft() const { return timeLeft_; }
    int hostilesLeft() const { return hostilesLeft_; }
    int totalHostiles() const { return totalHostiles_; }
    int basesLeft() const { return basesLeft_; }
    int enemiesHere() const { return enemyCount_; }
    bool docked() const { return docked_; }
    Status status() const { return status_; }
    const Names& names() const { return names_; }
    const std::vector<std::string>& log() const { return log_; }

private:
    int galaxy_[N][N] = {};
    bool known_[N][N] = {};
    char sector_[N][N] = {};
    Enemy enemies_[MAX_ENEMIES] = {};
    int enemyCount_ = 0;
    int qx_ = 0;
    int qy_ = 0;
    int sx_ = 0;
    int sy_ = 0;
    int energy_ = 0;
    int shields_ = 0;
    int torpedoes_ = 0;
    int timeLeft_ = 0;
    int hostilesLeft_ = 0;
    int totalHostiles_ = 0;
    int basesLeft_ = 0;
    bool docked_ = false;
    Status status_ = Status::Playing;
    Names names_;
    Rng rng_;
    std::vector<std::string> log_;

    void say(const char* fmt, ...) {
        char buf[96];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        log_.emplace_back(buf);
        if (static_cast<int>(log_.size()) > LOG_LINES) log_.erase(log_.begin());
    }

    float distanceTo(const Enemy& e) const {
        const float dx = static_cast<float>(e.x - sx_);
        const float dy = static_cast<float>(e.y - sy_);
        return std::max(1.0f, std::sqrt(dx * dx + dy * dy));
    }

    void freeCell(int& x, int& y) {
        do {
            x = rng_.range(N);
            y = rng_.range(N);
        } while (sector_[y][x] != '.');
    }

    void enterQuadrant() {
        for (int y = 0; y < N; y++) {
            for (int x = 0; x < N; x++) sector_[y][x] = '.';
        }
        sector_[sy_][sx_] = 'E';
        known_[qy_][qx_] = true;
        const int code = galaxy_[qy_][qx_];
        const int h = code / 100;
        const int b = (code / 10) % 10;
        const int s = code % 10;
        enemyCount_ = 0;
        int x = 0;
        int y = 0;
        for (int i = 0; i < h; i++) {
            freeCell(x, y);
            sector_[y][x] = 'H';
            enemies_[enemyCount_++] = {x, y, 100 + rng_.range(200)};
        }
        for (int i = 0; i < b; i++) {
            freeCell(x, y);
            sector_[y][x] = 'B';
        }
        for (int i = 0; i < s; i++) {
            freeCell(x, y);
            sector_[y][x] = '*';
        }
    }

    void announceContacts() {
        if (galaxy_[qy_][qx_] / 10 % 10 > 0) {
            say("%s: %s is friendly. Dock beside it to resupply.", names_.tactical.c_str(), names_.base.c_str());
        }
        if (enemyCount_ > 0) {
            say("%s: %d %s vessel%s! Shields up.", names_.tactical.c_str(), enemyCount_, names_.enemy.c_str(),
                enemyCount_ == 1 ? "" : "s");
        }
    }

    void destroyEnemy(int index) {
        sector_[enemies_[index].y][enemies_[index].x] = '.';
        for (int i = index; i < enemyCount_ - 1; i++) enemies_[i] = enemies_[i + 1];
        enemyCount_--;
        galaxy_[qy_][qx_] -= 100;
        hostilesLeft_--;
    }

    void checkDock() {
        bool near = false;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                const int x = sx_ + dx;
                const int y = sy_ + dy;
                if (x >= 0 && y >= 0 && x < N && y < N && sector_[y][x] == 'B') near = true;
            }
        }
        if (near) {
            const bool fresh = !docked_;
            energy_ = MAX_ENERGY - START_SHIELDS;
            shields_ = START_SHIELDS;
            torpedoes_ = MAX_TORPEDOES;
            if (fresh) say("Docked at %s: fully resupplied.", names_.base.c_str());
        }
        docked_ = near;
    }

    void enemyAttack() {
        for (int i = 0; i < enemyCount_ && status_ == Status::Playing; i++) {
            const float d = distanceTo(enemies_[i]);
            int hit = static_cast<int>(static_cast<float>(enemies_[i].energy) / d * (0.5f + rng_.unit()));
            if (docked_) hit /= 4;
            shields_ -= hit;
            say("%s: %s fires, %d damage.", names_.engineer.c_str(), names_.enemy.c_str(), hit);
            if (shields_ < 0) status_ = Status::LostDestroyed;
        }
    }

    void afterAction() {
        checkDock();
        if (hostilesLeft_ == 0) {
            status_ = Status::Won;
            return;
        }
        enemyAttack();
        if (status_ != Status::Playing) return;
        if (timeLeft_ <= 0) status_ = Status::LostTime;
        else if (energy_ + shields_ < 10) status_ = Status::LostStranded;
    }
};

inline const int Game::DX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
inline const int Game::DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
inline const char* const Game::DIR_NAMES[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

}
