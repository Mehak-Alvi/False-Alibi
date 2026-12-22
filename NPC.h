#pragma once

#include "Character.h"
#include <string>
#include <vector>

class NPC : public Character
{
private:
    bool questioned;

    int trust;
    int suspicionReaction;

    std::vector<std::string> dialogueResponses;

public:
    NPC(const std::string& name, const std::string& role);

    void question();

    bool isQuestioned() const;

    void increaseTrust(int amount);

    void decreaseTrust(int amount);

    int getTrust() const;

    void increaseSuspicionReaction(int amount);

    int getSuspicionReaction() const;

    void addDialogue(const std::string& dialogue);

    std::string getDialogueResponse() const;

    std::string getReaction() const;

    std::string getStatus() const;
};