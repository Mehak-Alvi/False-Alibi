#include "NPC.h"

NPC::NPC(const std::string& name, const std::string& role)
    : Character(name, role)
{
    questioned = false;
    trust = 50;
    suspicionReaction = 0;
}

void NPC::question()
{
    questioned = true;
}

bool NPC::isQuestioned() const
{
    return questioned;
}

void NPC::increaseTrust(int amount)
{
    if (amount <= 0)
        return;

    trust += amount;

    if (trust > 100)
        trust = 100;
}

void NPC::decreaseTrust(int amount)
{
    if (amount <= 0)
        return;

    trust -= amount;

    if (trust < 0)
        trust = 0;
}

int NPC::getTrust() const
{
    return trust;
}

void NPC::increaseSuspicionReaction(int amount)
{
    if (amount <= 0)
        return;

    suspicionReaction += amount;

    if (suspicionReaction > 100)
        suspicionReaction = 100;
}

int NPC::getSuspicionReaction() const
{
    return suspicionReaction;
}

void NPC::addDialogue(const std::string& dialogue)
{
    if (!dialogue.empty())
        dialogueResponses.push_back(dialogue);
}

std::string NPC::getDialogueResponse() const
{
    if (dialogueResponses.empty())
        return name + " has nothing to say.";

    std::string response;

    for (const std::string& dialogue : dialogueResponses)
    {
        response += dialogue + "\n";
    }

    return response;
}

std::string NPC::getReaction() const
{
    if (trust >= 70)
        return "Cooperative";

    if (trust >= 40)
        return "Neutral";

    return "Uncooperative";
}

std::string NPC::getStatus() const
{
    return "Name: " + name +
        "\nRole: " + role +
        "\nTrust: " + std::to_string(trust) +
        "\nSuspicion Reaction: " +
        std::to_string(suspicionReaction) +
        "\nReaction: " + getReaction() +
        "\nQuestioned: " +
        std::string(questioned ? "Yes" : "No");
}