#pragma once

#include <string>

class Evidence
{
private:
    std::string title;
    std::string description;
    std::string category;

    int caseStrengthValue;

    bool isAnalyzed;

public:
    Evidence(
        const std::string& title,
        const std::string& description,
        const std::string& category,
        int caseStrengthValue
    );

    std::string getTitle() const;

    std::string getDescription() const;

    std::string getCategory() const;

    int getCaseStrengthValue() const;

    bool getIsAnalyzed() const;

    void analyze();

    std::string getDetails() const;
};