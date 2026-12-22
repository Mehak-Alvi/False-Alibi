#include "Character.h"
Character::Character(const std::string& name, const std::string& role)
{
    this->name = name;
    this->role = role;
}

std::string Character::getName() const
{
    return name;
}

std::string Character::getRole() const
{
    return role;
}