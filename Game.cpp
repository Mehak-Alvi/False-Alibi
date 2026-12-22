#include "Game.h"
#include "Safehouse.h"
#include "NGOHeadquarters.h"
#include "TheDocks.h"
#include "Airport.h"

Game::Game()
    : currentDay(1),
    maxDays(7),
    currentLocationIndex(0),
    state(GameState::CASE_SELECT),
    lastLogMessage("Select a case file from the archive to begin your investigation.") {

    locations.push_back(std::make_unique<Safehouse>());
    locations.push_back(std::make_unique<NGOHeadquarters>());
    locations.push_back(std::make_unique<TheDocks>());
    locations.push_back(std::make_unique<Airport>());
}

void Game::startCase(int caseIndex) {
    if (caseIndex == 0) {
        resetGame();
    }
}

void Game::returnToCaseSelect() {
    state = GameState::CASE_SELECT;
}

void Game::travelTo(int locationIndex) {
    if (state != GameState::PLAYING) return;
    if (locationIndex < 0 || locationIndex >= static_cast<int>(locations.size())) return;

    if (!locations[locationIndex]->getIsUnlocked()) {
        lastLogMessage = locations[locationIndex]->getName() + " is locked. Gather more leads or wait until Day 5.";
        return;
    }

    currentLocationIndex = locationIndex;
    lastLogMessage = "Arrived at " + locations[currentLocationIndex]->getName() + ".";
}

void Game::performAction(int choice) {
    if (state != GameState::PLAYING) return;

    if (!player.spendActionPoint()) {
        lastLogMessage = "No Action Points left today! Click 'End Day' to advance to the next day.";
        return;
    }

    lastLogMessage = locations[currentLocationIndex]->explore(player, caseFile, choice);

    checkUnlocks();
    evaluateGameState();
}

void Game::nextDay() {
    if (state != GameState::PLAYING) return;

    if (currentDay >= maxDays) {
        if (caseFile.getCaseStrength() >= 75) {
            state = GameState::WON;
            lastLogMessage = "DAY 7 VERDICT: With " + std::to_string(caseFile.getCaseStrength()) + "% Case Strength, federal agents arrest Katrina Petrova on the tarmac! You win.";
        }
        else {
            state = GameState::LOST_TIME;
            lastLogMessage = "DAY 7 VERDICT: Time's up. With only " + std::to_string(caseFile.getCaseStrength()) + "% Case Strength, Katrina boards her plane and vanishes.";
        }
        return;
    }

    currentDay++;
    player.resetActionPoints();
    player.restoreEnergy(20);
    lastLogMessage = "Day " + std::to_string(currentDay) + " begins. Action Points reset to 3 (+20 overnight Energy).";

    checkUnlocks();
}

void Game::checkUnlocks() {
    if (!locations[3]->getIsUnlocked() && (currentDay >= 5 || caseFile.getCaseStrength() >= 40)) {
        locations[3]->unlock();
        lastLogMessage += " [NEW LOCATION UNLOCKED: Private Airport Hangar]";
    }
}

void Game::evaluateGameState() {
    if (caseFile.getSuspicion() >= 100) {
        state = GameState::LOST_SUSPICION;
        lastLogMessage = "BLOWN COVER: Suspicion reached 100%! Katrina's enforcers ambush your safehouse.";
    }
    else if (caseFile.getCaseStrength() >= 100) {
        state = GameState::WON;
        lastLogMessage = "AIRTIGHT CASE: 100% Case Strength! The DA issues an immediate warrant and arrests Katrina Petrova.";
    }
}

void Game::resetGame() {
    player = Player();
    caseFile = CaseFile();
    locations.clear();

    locations.push_back(std::make_unique<Safehouse>());
    locations.push_back(std::make_unique<NGOHeadquarters>());
    locations.push_back(std::make_unique<TheDocks>());
    locations.push_back(std::make_unique<Airport>());

    currentDay = 1;
    currentLocationIndex = 0;
    state = GameState::PLAYING;
    lastLogMessage = "Day 1: Katrina Petrova (alias Katrina Romanova) is using her NGO as a front. Gather 75%+ Case Strength before Day 7 ends - without letting Suspicion hit 100%.";
}

int Game::getCurrentDay() const { return currentDay; }
int Game::getMaxDays() const { return maxDays; }
int Game::getCurrentLocationIndex() const { return currentLocationIndex; }
GameState Game::getGameState() const { return state; }
std::string Game::getLastLogMessage() const { return lastLogMessage; }

const Player& Game::getPlayer() const { return player; }
const CaseFile& Game::getCaseFile() const { return caseFile; }
const Location& Game::getCurrentLocation() const { return *locations[currentLocationIndex]; }
const std::vector<std::unique_ptr<Location>>& Game::getLocations() const { return locations; }