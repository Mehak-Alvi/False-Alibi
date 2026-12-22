#pragma once
#include <vector>
#include <memory>
#include <string>
#include "Player.h"
#include "CaseFile.h"
#include "Location.h"

enum class GameState {
    CASE_SELECT,
    PLAYING,
    WON,
    LOST_SUSPICION,
    LOST_TIME
};

class Game {
private:
    Player player;
    CaseFile caseFile;
    std::vector<std::unique_ptr<Location>> locations;

    int currentDay;
    int maxDays;
    int currentLocationIndex;
    GameState state;
    std::string lastLogMessage;

    void checkUnlocks();
    void evaluateGameState();

public:
    Game();
    ~Game() = default;

    // Case selection & core loop actions called by UI
    void startCase(int caseIndex);
    void returnToCaseSelect();
    void travelTo(int locationIndex);
    void performAction(int choice);
    void nextDay();
    void resetGame();

    // Getters for the raylib UI to render
    int getCurrentDay() const;
    int getMaxDays() const;
    int getCurrentLocationIndex() const;
    GameState getGameState() const;
    std::string getLastLogMessage() const;

    const Player& getPlayer() const;
    const CaseFile& getCaseFile() const;
    const Location& getCurrentLocation() const;
    const std::vector<std::unique_ptr<Location>>& getLocations() const;
};