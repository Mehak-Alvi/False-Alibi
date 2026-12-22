#include "Evidence.h"

Evidence::Evidence(
    const std::string& title,
    const std::string& description,
    const std::string& category,
    int caseStrengthValue
)
{
    this->title = title;
    this->description = description;
    this->category = category;

    if (caseStrengthValue < 0)
        this->caseStrengthValue = 0;
    else
        this->caseStrengthValue = caseStrengthValue;

    isAnalyzed = false;
}

std::string Evidence::getTitle() const
{
    return title;
}

std::string Evidence::getDescription() const
{
    return description;
}

std::string Evidence::getCategory() const
{
    return category;
}

int Evidence::getCaseStrengthValue() const
{
    return caseStrengthValue;
}

bool Evidence::getIsAnalyzed() const
{
    return isAnalyzed;
}

void Evidence::analyze()
{
    isAnalyzed = true;
}

std::string Evidence::getDetails() const
{
    std::string status;

    if (isAnalyzed)
        status = "Analyzed";
    else
        status = "Not Analyzed";

    return "Evidence: " + title +
        "\nDescription: " + description +
        "\nCategory: " + category +
        "\nCase Strength Value: " +
        std::to_string(caseStrengthValue) +
        "\nStatus: " + status;
}