/*
 * Paragon Item Scaling - Chat Commands
 *
 * .paragon role tank|dps|healer  - Set your role (rested area only)
 * .paragon stat str|agi|int|spi  - Set your main stat (rested area only)
 * .paragon info                  - Show current role and stat
 */

#include "ParagonItemGen.h"
#include "CommandScript.h"
#include "Chat.h"
#include "Player.h"
#include "DatabaseEnv.h"
#include "CharacterDatabase.h"
#include <array>

using namespace Acore::ChatCommands;

static char const* RoleToString(ParagonRole role)
{
    switch (role)
    {
        case ROLE_TANK:   return "Tank";
        case ROLE_DPS:    return "DPS";
        case ROLE_HEALER: return "Healer";
        default:          return "Unknown";
    }
}

static char const* MainStatToString(uint8 modVal)
{
    switch (modVal)
    {
        case 4: return "Strength";
        case 3: return "Agility";
        case 5: return "Intellect";
        case 6: return "Spirit";
        default: return "Unknown";
    }
}

static bool IsInRestedArea(Player* player)
{
    return player->HasPlayerFlag(PLAYER_FLAGS_RESTING);
}

static bool HandleParagonRoleCommand(ChatHandler* handler, Tail args)
{
    Player* player = handler->GetPlayer();
    if (!player)
        return false;

    if (!IsInRestedArea(player))
    {
        handler->PSendSysMessage("|cffff0000[Paragon]|r You must be in a rested area (city/inn) to change your role.");
        return true;
    }

    std::string arg(args);
    // Trim whitespace
    while (!arg.empty() && arg.front() == ' ') arg.erase(arg.begin());
    while (!arg.empty() && arg.back() == ' ') arg.pop_back();

    ParagonRole role;
    if (arg == "tank")
        role = ROLE_TANK;
    else if (arg == "dps")
        role = ROLE_DPS;
    else if (arg == "healer")
        role = ROLE_HEALER;
    else
    {
        handler->PSendSysMessage("|cffff0000[Paragon]|r Usage: .paragon role tank|dps|healer");
        return true;
    }

    // Update or insert role, preserve mainStat
    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_INS_PARAGON_ROLE);
    stmt->SetData(0, player->GetGUID().GetCounter());
    stmt->SetData(1, static_cast<uint8>(role));
    stmt->SetData(2, static_cast<uint8>(role));
    CharacterDatabase.Execute(stmt);

    handler->PSendSysMessage("|cff00ff00[Paragon]|r Role set to: |cffffffff{}|r. New items will use this role.",
        RoleToString(role));
    return true;
}

static bool HandleParagonStatCommand(ChatHandler* handler, Tail args)
{
    Player* player = handler->GetPlayer();
    if (!player)
        return false;

    if (!IsInRestedArea(player))
    {
        handler->PSendSysMessage("|cffff0000[Paragon]|r You must be in a rested area (city/inn) to change your main stat.");
        return true;
    }

    std::string arg(args);
    while (!arg.empty() && arg.front() == ' ') arg.erase(arg.begin());
    while (!arg.empty() && arg.back() == ' ') arg.pop_back();

    uint8 mainStatMod;
    if (arg == "str" || arg == "strength")
        mainStatMod = 4; // ITEM_MOD_STRENGTH
    else if (arg == "agi" || arg == "agility")
        mainStatMod = 3; // ITEM_MOD_AGILITY
    else if (arg == "int" || arg == "intellect")
        mainStatMod = 5; // ITEM_MOD_INTELLECT
    else if (arg == "spi" || arg == "spirit")
        mainStatMod = 6; // ITEM_MOD_SPIRIT
    else
    {
        handler->PSendSysMessage("|cffff0000[Paragon]|r Usage: .paragon stat str|agi|int|spi");
        return true;
    }

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_UPD_PARAGON_ROLE_MAINSTAT);
    stmt->SetData(0, player->GetGUID().GetCounter());
    stmt->SetData(1, mainStatMod);
    stmt->SetData(2, mainStatMod);
    CharacterDatabase.Execute(stmt);

    handler->PSendSysMessage("|cff00ff00[Paragon]|r Main stat set to: |cffffffff{}|r. New items will use this stat.",
        MainStatToString(mainStatMod));
    return true;
}

static bool HandleParagonInfoCommand(ChatHandler* handler, Tail /*args*/)
{
    Player* player = handler->GetPlayer();
    if (!player)
        return false;

    CharacterDatabasePreparedStatement* roleStmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_PARAGON_ROLE);
    roleStmt->SetData(0, player->GetGUID().GetCounter());
    PreparedQueryResult result = CharacterDatabase.Query(roleStmt);

    if (!result)
    {
        handler->PSendSysMessage("|cffff0000[Paragon]|r No role set. Use .paragon role tank|dps|healer");
        return true;
    }

    uint8 role = (*result)[0].Get<uint8>();
    uint8 mainStatMod = (*result)[1].Get<uint8>();

    handler->PSendSysMessage("|cff00ff00[Paragon Item Scaling]|r");
    handler->PSendSysMessage("  Role: |cffffffff{}|r", RoleToString(static_cast<ParagonRole>(role)));
    handler->PSendSysMessage("  Main Stat: |cffffffff{}|r", MainStatToString(mainStatMod));

    // Show combat rating pool
    char const* poolDesc;
    switch (static_cast<ParagonRole>(role))
    {
        case ROLE_TANK:   poolDesc = "Dodge, Parry, Defense, Block, Hit, Expertise"; break;
        case ROLE_DPS:    poolDesc = "Crit, Haste, Hit, ArmorPen, Expertise, AP, SP"; break;
        case ROLE_HEALER: poolDesc = "Crit, Haste, Spell Power, MP5"; break;
        default:          poolDesc = "Unknown"; break;
    }
    handler->PSendSysMessage("  Combat Rating Pool: |cffffffff{}|r", poolDesc);

    // Show current spec
    CharacterDatabasePreparedStatement* specStmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_PARAGON_SPEC);
    specStmt->SetData(0, player->GetGUID().GetCounter());
    PreparedQueryResult specResult = CharacterDatabase.Query(specStmt);

    if (specResult)
    {
        uint8 specId = (*specResult)[0].Get<uint8>();
        handler->PSendSysMessage("  Talent Spec: |cffffffff{}|r (passive spells filtered by spec)",
            ParagonSpecName(static_cast<ParagonSpec>(specId)));
    }
    else
    {
        handler->PSendSysMessage("  Talent Spec: |cffff0000Not set|r — visit the Paragon Artificer NPC!");
    }

    // The passives worn and what they give right now (read from the auras, not from the items)
    std::vector<ParagonWornPassive> worn;
    ParagonItemGenGetWornPassives(player, worn);
    for (ParagonWornPassive const& passive : worn)
    {
        uint32 const spellId = ParagonItemGenPassiveSpell(passive.enchantmentId);
        if (passive.stacks)
            handler->PSendSysMessage("  Passive: |cffffffff{}|r worn {}x, copies add up",
                ParagonItemGenPassiveName(passive.enchantmentId), passive.copies);
        else
            handler->PSendSysMessage("  Passive: |cffffffff{}|r worn {}x, counts {}x",
                ParagonItemGenPassiveName(passive.enchantmentId), passive.copies,
                player->GetOwnedAuras().count(spellId));
    }

    static constexpr std::array<char const*, 5> STAT_NAMES =
        { "Strength", "Intellect", "Agility", "Spirit", "Stamina" };
    for (uint32 i = 0; i < STAT_NAMES.size(); ++i)
        if (int32 percent = ParagonItemGenStatPassiveTotal(player, i))
            handler->PSendSysMessage("  Passives in total: |cffffffff+{}% {}|r", percent, STAT_NAMES[i]);

    return true;
}

// ============================================================
// CommandScript registration
// ============================================================

class ParagonItemGenCommandScript : public CommandScript
{
public:
    ParagonItemGenCommandScript() : CommandScript("ParagonItemGenCommandScript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable paragonSubCommands =
        {
            { "role", HandleParagonRoleCommand, SEC_PLAYER, Console::No },
            { "stat", HandleParagonStatCommand, SEC_PLAYER, Console::No },
            { "info", HandleParagonInfoCommand, SEC_PLAYER, Console::No },
        };

        static ChatCommandTable commandTable =
        {
            { "paragon", paragonSubCommands },
        };

        return commandTable;
    }
};

void AddParagonItemGenCommandScripts()
{
    new ParagonItemGenCommandScript();
}
