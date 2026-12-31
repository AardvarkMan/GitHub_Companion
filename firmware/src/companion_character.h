#pragma once
#include <cstring>

enum class CompanionCharacter { Cat, Raccoon, Labrador, Bunny };

inline bool parseCharacter(const char* value, CompanionCharacter& character) {
    if (!value || std::strcmp(value, "cat") == 0) character = CompanionCharacter::Cat;
    else if (std::strcmp(value, "raccoon") == 0) character = CompanionCharacter::Raccoon;
    else if (std::strcmp(value, "labrador") == 0) character = CompanionCharacter::Labrador;
    else if (std::strcmp(value, "bunny") == 0) character = CompanionCharacter::Bunny;
    else return false;
    return true;
}
