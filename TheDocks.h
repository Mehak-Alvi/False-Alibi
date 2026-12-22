#pragma once
#include "Location.h"

class TheDocks : public Location {
private:
	bool warehouseSearched;
	bool dockworkerQuestioned;
public:
	TheDocks();
	~TheDocks();
	std::string explore(Player& player, CaseFile& caseFile, int choice) override;
};