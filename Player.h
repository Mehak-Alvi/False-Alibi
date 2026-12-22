#pragma once
#include "Character.h"
#include <string>
#include <vector>

class Player : public Character
{
private:
    int energy;
    int actionPoints;

    std::vector<std::string> inventory;

public:
    Player();

    Player(const std::string& name, const std::string& role);

    bool spendEnergy(int amount);

    void restoreEnergy(int amount);

    void addItem(const std::string& item);

    bool hasItem(const std::string& item) const;

    int getEnergy() const;

    int getActionPoints() const;

    bool spendActionPoint();

    void resetActionPoints();

    std::string getStatus() const;

    std::vector<std::string> getInventory() const;
};