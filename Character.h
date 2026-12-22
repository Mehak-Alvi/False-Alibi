#pragma once

#include <string>

class Character
{
protected:
    std::string name;
    std::string role;

public:
    Character(const std::string& name, const std::string& role);

    virtual ~Character() = default;

    std::string getName() const;
    std::string getRole() const;

    virtual std::string getStatus() const = 0;
};