/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Alt bots learn their class spells the way a player does (design decision 0017): they walk to a class trainer
 * of their class when one is near, pay for what they can afford, and otherwise tell their master that they have spells
 * to train. Random bots keep learning their class spells on level-up (AutoMaintenanceOnLevelupAction), but learn
 * their professions the same paid way at a trade skill trainer they pass (BT-197).
 */

#ifndef MOD_AWARE_BOTS_BOTTRAINING_H
#define MOD_AWARE_BOTS_BOTTRAINING_H

#include "Define.h"

class Creature;
class Player;
class PlayerbotAI;

namespace BotTraining
{
    // AiPlayerbot.AltBotsVisitTrainers (default 1).
    bool Enabled();

    // AiPlayerbot.RandomBotsVisitTrainers (default 1): random bots learn their professions at trainers (BT-197).
    bool RandomBotsEnabled();

    // AiPlayerbot.RandomBotsEarnFirstRanks (default 0, BT-778): the free trainer sweep teaches random bots no trade skill
    // spell, and they pay for their first ranks at the unclassed profession trainers too.
    bool EarnFirstRanks();

    // BT-778: the primary skill of this random bot's stored pair that it has not learned, when it may go and learn it now
    // (switch on, a primary slot free, a few copper to spare, the last try long enough ago), else 0. Kept per bot for a minute.
    uint32 FirstRankWanted(PlayerbotAI* botAI, Player* bot);

    // This trainer teaches the bot the first rank of `skill` right now (level, slot and stored pair allow it).
    bool TeachesFirstRank(Player* bot, Creature* trainer, uint32 skill);

    // The nearest trainer on the bot's map that teaches the first rank of `skill`, from the spawns of the world data
    // (built once). False when there is none or it is further than ProfessionTrainerPolicy::FAR_TRAINER_YARDS.
    bool FindFarTrainer(Player* bot, uint32 skill, uint32& mapId, float& x, float& y, float& z, uint32& entry);

    // The bot set out for (or chose) a first rank errand: the next one waits ProfessionTrainerPolicy::TRY_GAP_MS.
    // `noTrainerFound`: the nearest trainer search came up empty, so the next try waits longer.
    void NoteFirstRankTry(Player* bot, bool noTrainerFound = false);

    // The walk to a far trainer ended at the trainer's town: the errand there may be chosen at once.
    void ClearFirstRankTry(Player* bot);

    // The setting that applies to this bot: RandomBotsEnabled for a random bot, Enabled for an alt.
    bool EnabledFor(Player* bot);

    // AiPlayerbot.AltBotTrainerRange: how far an alt walks to a trainer it can see, in yards (default 100).
    float Range();

    // Class spells the bot could learn now at a trainer of its class (level, prerequisites and known spells checked;
    // money is not).
    uint32 CountLearnable(Player* bot);

    // The nearest living class trainer of the bot's class (for a random bot also a trade skill trainer of its own
    // professions) within Range() that teaches it a spell it can learn now, or nullptr.
    Creature* FindNearbyTrainer(PlayerbotAI* botAI, Player* bot);

    // Forget the kept FindNearbyTrainer answer, after learning.
    void Forget(Player* bot);

    // Spells this trainer teaches the bot now (money not checked).
    uint32 CountLearnableAt(Player* bot, Creature* trainer);

    // Learns every spell the trainer teaches the bot now and the bot can afford, paying for each. Returns the count.
    uint32 LearnAffordable(PlayerbotAI* botAI, Player* bot, Creature* trainer);
}

#endif
