#include "BotProfessionProgress.h"
#include "TestHarness.h"

using BotProfessionProgress::MayTrain;
using BotProfessionProgress::StoredPair;

namespace
{
constexpr std::uint32_t MINING = 186;
constexpr std::uint32_t HERBALISM = 182;
constexpr std::uint32_t TAILORING = 197;
constexpr std::uint32_t FISHING = 356;
}

TEST(profession_secondary_skills_are_open_to_every_bot)
{
    StoredPair const pair = {MINING, true, HERBALISM, true};
    CHECK(MayTrain(false, true, FISHING, pair, false));
}

TEST(profession_primary_only_from_the_stored_pair)
{
    StoredPair const pair = {MINING, true, HERBALISM, true};
    CHECK(MayTrain(true, false, MINING, pair, false));
    CHECK(MayTrain(true, false, HERBALISM, pair, true));
    CHECK(!MayTrain(true, false, TAILORING, pair, false));
    // A profession the bot somehow knows outside its pair gets no new ranks either.
    CHECK(!MayTrain(true, false, TAILORING, pair, true));
}

TEST(profession_without_a_pair_only_ranks_of_a_known_profession)
{
    StoredPair const none = {0, false, 0, false};
    CHECK(MayTrain(true, false, TAILORING, none, true));
    CHECK(!MayTrain(true, false, TAILORING, none, false));
}

TEST(profession_unknown_skill_is_refused)
{
    StoredPair const pair = {MINING, true, HERBALISM, true};
    CHECK(!MayTrain(false, false, 0, pair, false));
    CHECK(!MayTrain(true, false, 0, pair, false));
}

TEST(profession_free_slots_count_only_learned_primaries)
{
    CHECK(BotProfessionProgress::FreePrimarySlots(2, 0) == 2);
    CHECK(BotProfessionProgress::FreePrimarySlots(2, 1) == 1);
    CHECK(BotProfessionProgress::FreePrimarySlots(2, 2) == 0);
    CHECK(BotProfessionProgress::FreePrimarySlots(2, 3) == 0);
}

TEST(profession_the_sweep_teaches_a_random_bot_no_trade_skill_spell_when_earned)
{
    using BotProfessionProgress::SweepMayTeach;
    // Off: the old behaviour, nothing changes.
    CHECK(SweepMayTeach(false, true, true));
    // On: a random bot gets no trade skill spell from the free sweep; everything else, and every other bot, is untouched.
    CHECK(!SweepMayTeach(true, true, true));
    CHECK(SweepMayTeach(true, true, false));
    CHECK(SweepMayTeach(true, false, true));
}

TEST(profession_a_random_bot_walks_to_unclassed_profession_trainers_when_earned)
{
    using BotProfessionProgress::ProfessionTrainerFor;
    // A trade skill trainer always counts.
    CHECK(ProfessionTrainerFor(false, true, false, 0));
    CHECK(ProfessionTrainerFor(true, true, false, 0));
    // The apprentice trainer is a plain (type 0) trainer with no class: only with the switch on.
    CHECK(!ProfessionTrainerFor(false, false, true, 0));
    CHECK(ProfessionTrainerFor(true, false, true, 0));
    // A class trainer of some class is not a profession trainer.
    CHECK(!ProfessionTrainerFor(true, false, true, 8));
    CHECK(!ProfessionTrainerFor(true, false, false, 0));
}
