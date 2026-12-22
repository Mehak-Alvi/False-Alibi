#pragma once
#include "Location.h"

class NGOHeadquarters : public Location {
private:
	bool officeSearched;
	bool receptionistQuestioned;
public:
	NGOHeadquarters();
	std::string explore(Player& player, CaseFile& caseFile, int choice) override;
};
