#pragma once
#include <string>

class Player;
class CaseFile;

class Location {
protected:
	std::string name;
	std::string description;
	bool isUnlocked;
	int EnergyCost;
public:
	Location(std::string name, std::string description, bool isUnlocked, int energyCost);
	virtual ~Location();
	virtual std::string explore(Player& player, CaseFile& caseFile, int choice) = 0;
	std::string getName()const;
	std::string getDescription()const;
	bool getIsUnlocked();
	int getEnergyCost();
	void unlock();
};