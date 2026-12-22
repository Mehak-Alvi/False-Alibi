#pragma once
#include "Location.h"

class Safehouse : public Location {
private:
	int energyRestore;
public:
	Safehouse();
	~Safehouse();
	std::string explore(Player& player, CaseFile& caseFile, int choice) override;

};