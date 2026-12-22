#include "Player.h"

Player::Player()
    : Character("Victor", "Private Investigator"),
    energy(100),
    actionPoints(3)
{
}

Player::Player(const std::string& name, const std::string& role)
    : Character(name, role),
    energy(100),
    actionPoints(3)
{
}

bool Player::spendEnergy(int amount)
{
    if (amount < 0 || amount > energy)
        return false;

    energy -= amount;
    return true;
}

void Player::restoreEnergy(int amount)
{
    if (amount <= 0)
        return;

    energy += amount;

    if (energy > 100)
        energy = 100;
}

void Player::addItem(const std::string& item)
{
    if (item.empty())
        return;

    if (!hasItem(item))
        inventory.push_back(item);
}

bool Player::hasItem(const std::string& item) const
{
    for (const std::string& existingItem : inventory)
    {
        if (existingItem == item)
            return true;
    }

    return false;
}

int Player::getEnergy() const
{
    return energy;
}

int Player::getActionPoints() const
{
    return actionPoints;
}

bool Player::spendActionPoint()
{
    if (actionPoints <= 0)
        return false;

    actionPoints--;
    return true;
}

void Player::resetActionPoints()
{
    actionPoints = 3;
}

std::string Player::getStatus() const
{
    return "Name: " + name +
        "\nRole: " + role +
        "\nEnergy: " + std::to_string(energy) +
        "\nAction Points: " + std::to_string(actionPoints);
}

std::vector<std::string> Player::getInventory() const
{
    return inventory;
}