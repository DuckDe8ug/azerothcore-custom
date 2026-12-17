/*
 * mod-mythic-plus-classic : upgrade-level math (no AzerothCore dependencies, so it can be unit tested on its own)
 *
 * Every stat bonus that rolls gets an "upgrade level" 1..10. Its chance row depends on the Mythic+ tier (0..9):
 *
 *     p(L, T) = (1 - T/9) * b[L] + (T/9) * b[11 - L]
 *
 * b is the base row (MythicPlus.Upgrade.BaseChances, default 25 20 16 12 9 7 5 3 2 1). Tier 0 is exactly b, tier 9 is
 * b reversed (1 2 3 5 7 9 12 16 20 25), and the tiers in between blend the two, so every row keeps b's total (100).
 */
#ifndef MOD_MYTHIC_PLUS_UPGRADE_MATH_H
#define MOD_MYTHIC_PLUS_UPGRADE_MATH_H

#include <array>
#include <cstdint>

namespace MythicPlus
{
    constexpr uint8_t UPGRADE_LEVELS   = 10;
    constexpr uint8_t UPGRADE_MAX_TIER = 9;

    using UpgradeRow = std::array<float, UPGRADE_LEVELS>;

    inline UpgradeRow DefaultUpgradeBaseRow() { return { 25.f, 20.f, 16.f, 12.f, 9.f, 7.f, 5.f, 3.f, 2.f, 1.f }; }

    // chance (same unit as the base row, i.e. percent) of upgrade level 'level' (1..10) at Mythic+ tier 'tier' (0..9)
    inline float UpgradeLevelChance(UpgradeRow const& base, uint8_t level, uint8_t tier)
    {
        if (level < 1 || level > UPGRADE_LEVELS)
            return 0.f;
        if (tier > UPGRADE_MAX_TIER)
            tier = UPGRADE_MAX_TIER;
        float t = float(tier) / float(UPGRADE_MAX_TIER);
        return (1.f - t) * base[level - 1] + t * base[UPGRADE_LEVELS - level]; // b[11 - L] with 1-based L
    }

    inline UpgradeRow UpgradeChanceRow(UpgradeRow const& base, uint8_t tier)
    {
        UpgradeRow row{};
        for (uint8_t l = 1; l <= UPGRADE_LEVELS; ++l)
            row[l - 1] = UpgradeLevelChance(base, l, tier);
        return row;
    }

    // r is a uniform random number in [0, 1). Returns the upgrade level 1..10.
    inline uint8_t PickUpgradeLevel(UpgradeRow const& base, uint8_t tier, float r)
    {
        UpgradeRow row = UpgradeChanceRow(base, tier);
        float total = 0.f;
        for (float p : row)
            total += p;
        if (total <= 0.f)
            return 1;
        float x = r * total;
        for (uint8_t l = 1; l <= UPGRADE_LEVELS; ++l)
        {
            if (x < row[l - 1])
                return l;
            x -= row[l - 1];
        }
        return UPGRADE_LEVELS;
    }
}

#endif
