#include"NGOHeadquarters.h"
#include "Player.h"
#include "CaseFile.h"
NGOHeadquarters::NGOHeadquarters() : Location("NGO Headquarters", "Katrina's polished charity front. Marble floors, nervous staff, and locked filing cabinets.", true, 0), officeSearched(false), receptionistQuestioned(false) {}

std::string NGOHeadquarters::explore(Player& player, CaseFile& caseFile, int choice) {
	switch (choice) {
	case 1: {
		if (!player.spendEnergy(15)) {
			return "You're too exhausted to slip past security. Head back to the Safehouse and rest.";
		}

		if (officeSearched) {
			caseFile.increaseSuspicion(5);
			return "You already copied the ledger. Lingering near Katrina's office only draws attention. (+5 Suspicion)";
		}

		officeSearched = true;
		caseFile.addEvidence("Falsified NGO Donor Ledger");
		caseFile.increaseSuspicion(20);
		player.addItem("NGO Passkey");
		return "You pick the lock to Katrina's office and photograph a falsified donor ledger, pocketing a spare passkey. (+10% Case Strength, +20 Suspicion)";
	}
	case 2: {
		if (!player.spendEnergy(10)) {
			return "You don't have enough energy to press the staff for answers.";
		}

		if (receptionistQuestioned) {
			caseFile.increaseSuspicion(10);
			return "The receptionist refuses to say another word and reaches for the phone. (+10 Suspicion)";
		}

		receptionistQuestioned = true;
		caseFile.addEvidence("Late-Night Dock Shipment Schedule");
		caseFile.increaseSuspicion(10);
		return "You charm the receptionist into letting slip that 'relief crates' leave for Pier 9 after midnight. (+10% Case Strength, +10 Suspicion)";
	}
	case 3: {
		if (!player.spendEnergy(5)) {
			return "You're too tired to keep your eyes open in the lobby.";
		}

		caseFile.increaseCaseStrength(5);
		caseFile.increaseSuspicion(5);
		return "You blend in with the donors and note the license plates of Katrina's couriers. (+5% Case Strength, +5 Suspicion)";
	}
	default:
		return "You adjust your trench coat in the marble lobby, watching the guards.";
	}
}

