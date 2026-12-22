#include "TheDocks.h"
#include "Player.h"
#include "CaseFile.h"
TheDocks:: TheDocks ():Location("The Docks (Pier 9)", "Fog-choked shipping yards. Rusty cranes loom over unmarked NGO relief crates.", true, 0), warehouseSearched(false), dockworkerQuestioned(false) {}
TheDocks::~TheDocks() {}
std::string TheDocks::explore(Player& player, CaseFile& caseFile, int choice) {
	switch (choice) {
	case 1: {
		if (!player.hasItem("NGO Passkey")) {
			return "The Pier 9 warehouse is padlocked with an NGO security seal. You need a passkey from Katrina's office first.";
		}
		if (!player.spendEnergy(20)) {
			return "You're too exhausted to pry open the crates. Rest at the Safehouse first.";
		}
		if (warehouseSearched) {
			caseFile.increaseSuspicion(10);
			return "The warehouse is already empty—patrol guards nearly spotted your flashlight. (+10 Suspicion)";
		}
		warehouseSearched = true;
		caseFile.addEvidence("Smuggled Contraband Manifest");
		caseFile.increaseSuspicion(15);
		return "You unlock the warehouse with the NGO Passkey and photograph crates of stolen artifacts disguised as aid. (+15% Case Strength, +15 Suspicion)";
	}
	case 2: {
		if (!player.spendEnergy(10)) {
			return "You don't have enough energy to track down the night crew.";
		}
		if (dockworkerQuestioned) {
			caseFile.increaseSuspicion(10);
			return "The dockworker tells you to get lost before Katrina's men see you talking. (+10 Suspicion)";
		}
		dockworkerQuestioned = true;
		caseFile.addEvidence("Airport Cargo Flight Number");
		caseFile.increaseSuspicion(10);
		return "A nervous dockworker slips you a manifest: Katrina's final shipment leaves from the private Airport hangar on Day 7. (+10% Case Strength, +10 Suspicion)";
	}
	case 3: {
		if (!player.spendEnergy(5)) {
			return "The harbor fog is too thick and you're too tired to keep watch.";
		}

		caseFile.increaseCaseStrength(5);
		caseFile.increaseSuspicion(5);
		return "You watch from the shadows and log the arrival times of the smuggling trucks. (+5% Case Strength, +5 Suspicion)";
	}
	default:
		return "Waves slap against Pier 9 as you scan the fog for movement.";
	}
}