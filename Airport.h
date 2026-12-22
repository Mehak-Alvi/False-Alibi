#pragma once
#include "Location.h"
class Airport :public Location 
{public:
	Airport();
	std::string explore(Player& player, CaseFile& caseFile, int choice) override;
private:
	bool hangarSearched;
	bool officerQuestioned;


};

