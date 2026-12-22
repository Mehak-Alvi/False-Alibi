#include "Safehouse.h"
#include "Player.h"
#include "CaseFile.h"

Safehouse::Safehouse()
    : Location(
        "Victor's Safehouse",
        "A dimly lit apartment above a jazz club. Coffee, rain, and a corkboard of leads.",
        true,
        0),
    energyRestore(40) {
}

Safehouse::~Safehouse() {}

std::string Safehouse::explore(Player& player, CaseFile& caseFile, int choice) {
    switch (choice) {
    case 1:
        player.restoreEnergy(energyRestore);
        return "You pour a mug of black coffee and catch a few hours of sleep. (+40 Energy)";
    case 2: {
        if (caseFile.getEvidenceCount() == 0) {
            return "No evidence collected yet. Investigate NGO HQ, the Docks, or the Airport first.";
        }
        if (!player.spendEnergy(10)) {
            return "You're too exhausted to analyze case files right now. Rest first.";
        }
        std::string result = caseFile.analyzeEvidence();
        if (result.empty()) {
            return "You pin the latest clues to the corkboard and cross-reference dates.";
        }
        return result;
    }
    case 3:
        return "You flip through your dossier on Katrina's network. Check the right-hand Dossier panel for full details.";
    default:
        return "You stand by the rain-streaked window, deciding your next move.";
    }
}