#include "CaseFile.h"

CaseFile::CaseFile()
{
    suspicion = 0;
    caseStrength = 0;
}

bool CaseFile::addEvidence(const std::string& title)
{
    if (title.empty())
        return false;

    for (const Evidence& evidence : evidenceList)
    {
        if (evidence.getTitle() == title)
            return false;
    }

    Evidence newEvidence(
        title,
        "An important clue discovered during the investigation.",
        "General",
        10
    );

    if (title == "Falsified NGO Donor Ledger")
    {
        newEvidence = Evidence(
            title,
            "Financial records reveal suspicious donations and inconsistencies in NGO accounts.",
            "Financial Evidence",
            20
        );
    }
    else if (title == "Late-Night Dock Shipment Schedule")
    {
        newEvidence = Evidence(
            title,
            "A shipment schedule reveals unusual deliveries connected to the docks.",
            "Logistical Evidence",
            20
        );
    }
    else if (title == "Smuggled Contraband Manifest")
    {
        newEvidence = Evidence(
            title,
            "Shipping manifest showing stolen antiquities concealed inside NGO relief crates.",
            "Logistical Evidence",
            15
        );
    }
    else if (title == "Airport Cargo Flight Number")
    {
        newEvidence = Evidence(
            title,
            "Flight log linking a private charter departure to Katrina's Day 7 shipment.",
            "Logistical Evidence",
            10
        );
    }
    else if (title == "Katrina's Private Hangar Manifest")
    {
        newEvidence = Evidence(
            title,
            "Photographed hangar manifest documenting forged diplomatic crates.",
            "Logistical Evidence",
            20
        );
    }
    else if (title == "Bribed Customs Clearance Stamp")
    {
        newEvidence = Evidence(
            title,
            "Stamped clearance papers signed under NGO authorization without inspection.",
            "Official Records",
            15
        );
    }

    evidenceList.push_back(newEvidence);
    increaseCaseStrength(newEvidence.getCaseStrengthValue());

    return true;
}

void CaseFile::increaseSuspicion(int amount)
{
    if (amount <= 0)
        return;

    suspicion += amount;
    if (suspicion > 100)
        suspicion = 100;
}

void CaseFile::increaseCaseStrength(int amount)
{
    if (amount <= 0)
        return;

    caseStrength += amount;
    if (caseStrength > 100)
        caseStrength = 100;
}

std::string CaseFile::analyzeEvidence()
{
    int analyzedCount = 0;
    int bonusStrength = 0;

    for (Evidence& evidence : evidenceList)
    {
        if (!evidence.getIsAnalyzed())
        {
            evidence.analyze();
            bonusStrength += 5;
            analyzedCount++;
        }
    }

    increaseCaseStrength(bonusStrength);

    if (analyzedCount == 0)
        return "All collected evidence has already been analyzed.";

    return "Evidence Analysis Complete!\n"
        "Clues Analyzed: " + std::to_string(analyzedCount) +
        "\nBonus Case Strength: +" + std::to_string(bonusStrength) +
        "\nCurrent Case Strength: " + std::to_string(caseStrength);
}

int CaseFile::getCaseStrength() const { return caseStrength; }
int CaseFile::getSuspicion() const { return suspicion; }
int CaseFile::getEvidenceCount() const { return static_cast<int>(evidenceList.size()); }
std::vector<Evidence> CaseFile::getEvidenceList() const { return evidenceList; }

std::string CaseFile::getDossierSummary() const
{
    std::string dossier;

    dossier += "================================\n";
    dossier += "       INVESTIGATION DOSSIER\n";
    dossier += "================================\n";
    dossier += "\nCase Strength: " + std::to_string(caseStrength) + "/100";
    dossier += "\nSuspicion: " + std::to_string(suspicion) + "/100";
    dossier += "\nEvidence Collected: " + std::to_string(evidenceList.size());
    dossier += "\n\n---------- EVIDENCE ----------\n";

    if (evidenceList.empty())
    {
        dossier += "\nNo evidence collected yet.\n";
    }
    else
    {
        for (const Evidence& evidence : evidenceList)
        {
            dossier += "\nTitle: " + evidence.getTitle();
            dossier += "\nCategory: " + evidence.getCategory();
            dossier += "\nDescription: " + evidence.getDescription();
            dossier += "\nStatus: ";
            dossier += evidence.getIsAnalyzed() ? "Analyzed\n" : "Not Analyzed\n";
            dossier += "------------------------------\n";
        }
    }

    dossier += "\n================================\n";
    return dossier;
}