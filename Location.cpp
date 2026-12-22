#include "Location.h"

Location::Location(std::string name, std::string description, bool isUnlocked, int energyCost) : name(name), description(description), isUnlocked(isUnlocked), EnergyCost(energyCost) {}

std::string Location::getName() const {
	return name;
}
Location::~Location() {}
std::string Location::getDescription()const {
	return description;
}

bool Location::getIsUnlocked() {
	return isUnlocked;
}

int Location::getEnergyCost() {
	return EnergyCost;
}

void Location::unlock() {
	isUnlocked = true;
}