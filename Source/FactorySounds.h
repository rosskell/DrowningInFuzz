#pragma once
#include <vector>
#include <utility>

namespace FactorySounds
{
inline constexpr auto key = "Fuzz";
struct Preset
{
    const char* title;
    std::vector<std::pair<const char*, float>> values;
};
inline const std::vector<Preset> bank {
    { "Drown", { } },
    { "Original Mk I", {
        { "bias", -0.12f }, { "breakup", 0.0f }, { "crackle", 0.0f }, { "drive", 65.0f },
        { "dying", 0.35f }, { "dymode", 0.0f }, { "mix", 1.0f }, { "mk3", 0.0f },
        { "tone", 0.9f }, { "warmth", 0.35f }, } },
    { "Velvet Rhythm", {
        { "drive", 27.0f }, { "tone", 0.42f }, { "bias", 0.08f }, { "dying", 0.12f },
        { "crackle", 0.0f }, { "breakup", 0.08f }, { "mix", 0.55f }, { "mk3", 0.0f },
        { "voicing", 1.0f }, } },
    { "Broken Radio", {
        { "drive", 53.0f }, { "tone", 0.68f }, { "dying", 0.86f }, { "dymode", 1.0f },
        { "crackle", 82.0f }, { "breakup", 0.9f }, { "warmth", 0.35f }, { "mix", 0.76f },
        { "level", -9.0f }, } },
    { "Singing Lead", {
        { "drive", 78.0f }, { "tone", 0.56f }, { "bias", 0.06f }, { "dying", 0.17f },
        { "breakup", 0.29f }, { "crackle", 9.0f }, { "mix", 0.87f }, { "level", -9.0f }, } },
    { "Low End Ember", {
        { "drive", 39.0f }, { "tone", 0.28f }, { "dying", 0.15f }, { "breakup", 0.16f },
        { "crackle", 3.0f }, { "mix", 0.31f }, } },
};
}
