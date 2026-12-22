#pragma once

#include "Evidence.h"
#include <vector>
#include <string>

class CaseFile
{
private:
    std::vector<Evidence> evidenceList;

    int suspicion;
    int caseStrength;

public:
    CaseFile();

    bool addEvidence(const std::string& title);

    void increaseSuspicion(int amount);

    void increaseCaseStrength(int amount);

    std::string analyzeEvidence();

    int getCaseStrength() const;

    int getSuspicion() const;

    std::string getDossierSummary() const;

    int getEvidenceCount() const;

    std::vector<Evidence> getEvidenceList() const;
};