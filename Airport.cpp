#include "Airport.h"
#include "Player.h"
#include "CaseFile.h"

Airport::Airport()
    : Location(
        "Private Airport Hangar",
        "A private hangar with a sleek jet and a cargo plane. Security cameras and guards patrol the area.",
        false,
        0),
    hangarSearched(false),
    officerQuestioned(false) {
}

std::string Airport::explore(Player& player, CaseFile& caseFile, int choice) {
    switch (choice) {
    case 1: {
        if (!player.spendEnergy(20)) {
            return "You're too exhausted to slip onto the tarmac. Rest at the Safehouse first.";
        }

        if (hangarSearched) {
            caseFile.increaseSuspicion(15);
            return "You already photographed the cargo plane—armed guards sweep the hangar with floodlights. (+15 Suspicion)";
        }

        hangarSearched = true;
        caseFile.addEvidence("Katrina's Private Hangar Manifest");
        caseFile.increaseSuspicion(20);
        return "You slip beneath the wing and snap photos of Katrina's forged diplomatic crates being loaded aboard. (+20% Case Strength, +20 Suspicion)";
    }
    case 2: {
        if (!player.spendEnergy(15)) {
            return "You don't have enough energy to corner the customs officer.";
        }

        if (officerQuestioned) {
            caseFile.increaseSuspicion(15);
            return "The customs officer panics and signals airport security toward your position. (+15 Suspicion)";
        }

        officerQuestioned = true;
        caseFile.addEvidence("Bribed Customs Clearance Stamp");
        caseFile.increaseSuspicion(15);
        return "You corner the on-duty customs officer; he cracks and hands over the stamped clearance papers signed by Katrina's NGO. (+15% Case Strength, +15 Suspicion)";
    }
    case 3: {
        if (!player.spendEnergy(5)) {
            return "The rain is freezing and you're too drained to hold your vantage point.";
        }

        caseFile.increaseCaseStrength(5);
        caseFile.increaseSuspicion(5);
        return "You watch from the perimeter fence and record the tail number and departure window. (+5% Case Strength, +5 Suspicion)";
    }
    default:
        return "Propellers roar in the distance as you scan the wet tarmac.";
    }
}