/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_TIER_LINES_TEXT_H
#define AWARE_BOTS_TIER_LINES_TEXT_H

#include <cstddef>

// The hidden tier hints in natural chat (ADR 0037 point 3): the pools a random bot draws from when it joins a group with a
// human, accepts, wins or loses a duel against a human, and when it mentions a promotion. They are the same lines as the text
// table rows of sql/playerbots/updates/db_playerbots/2026_12_06_00.sql (`tier_<moment>_<tier>`), kept here as the fallback
// when the table has none (DECLINE_ROLE is the pool `tier_decline_role`: what a bot says when it turns down a tank or healer
// role it is not ready for, in a player's dungeon group). A casual bot types the way a casual player does, so a typo in its pool is deliberate. Free of game
// types, so tests/ can check the pools.
namespace TierLinesText
{
struct Pool
{
    char const* const* lines;
    std::size_t count;
};

constexpr char const* JOIN_CASUAL[] = {
    "hi all, still getting used to this :)",
    "hello! still learning, hope that's ok",
    "hey, bear with me if I mess up",
    "hi everyone, I'll do my best!",
    "hey all, still figuring things out here",
    "hello :) might be a little rusty",
    "hi! learning as I go, be nice haha",
    "hey folks, hope I can keep up",
    "hiya, still getting the hang of things",
    "hello all, sorry in advance if I'm slow",
    "hey! I may need a little patience :)",
    "hi guys, stil learning but happy to be here"
};

constexpr char const* JOIN_GOOD[] = {
    "hey everyone :)",
    "Hi all, thanks for the invite!",
    "hello hello",
    "hey folks, good to see you",
    "hi! ready when you are",
    "hey all, let's have a good run",
    "hiya, thanks for having me",
    "hello everyone!",
    "hey, glad to join you",
    "hi all :)",
    "heya, looking forward to this",
    "hello! let's get going"
};

constexpr char const* JOIN_EXPERT[] = {
    "Hello, everyone.",
    "Hey all.",
    "Hi, good to be here.",
    "Hello. Ready when you are.",
    "Hey, thanks for the invite.",
    "Hi everyone.",
    "Hello there.",
    "Hey. Let's get started.",
    "Hi all, good to see you.",
    "Hello, glad to join.",
    "Evening, everyone.",
    "Hey folks."
};

constexpr char const* ACCEPT_CASUAL[] = {
    "ok but go easy on me :)",
    "haha sure, I'm still learning",
    "alright, don't laugh if I mess up",
    "sure! I haven't done this much",
    "ok, but I might hit the wrong buttons lol",
    "let's try, I'm a bit rusty",
    "haha ok, no promises here",
    "sure, still getting used to this",
    "alright, I'll try to last a few seconds",
    "ok ok, take it easy on me!",
    "let's go, though I'm probly gonna lose",
    "sure :) hope I remember what to do"
};

constexpr char const* ACCEPT_GOOD[] = {
    "sure, I'm a little rusty though",
    "alright, haven't dueled in a while",
    "ok, trying something different today",
    "sure! just respecced, so we'll see",
    "let's go, still getting used to this spec",
    "haha alright, no judging the opener",
    "sure, first time trying this spec",
    "ok, might be a bit messy",
    "yeah, haven't warmed up yet though",
    "alright, go easy if I fumble this",
    "sure thing, experimenting a bit today",
    "ok let's see if I remember how this goes"
};

constexpr char const* WIN_CASUAL[] = {
    "wow I actually won!!",
    "haha no way, gg!",
    "oh wow, that worked!",
    "I did it! gg :)",
    "wait, I won? nice!",
    "WOW! I'm getting better at this",
    "haha I can't believe that worked",
    "yay! good fight!",
    "omg that was close, gg",
    "woo! thought I was done for",
    "nice!! I finaly got one",
    "haha wow, thanks for the fight!"
};

constexpr char const* WIN_GOOD[] = {
    "oh nice, didn't expect that! gg",
    "haha that was close, gg!",
    "wow, thought you had me there",
    "yes! good fight :)",
    "oh wow, that worked out",
    "nice! wasn't sure I'd pull that off",
    "haha I'll take it, gg",
    "woo, that was a close one",
    "oh man, thought I was done for",
    "nice one! happy with how that went",
    "wow gg, that could've gone either way",
    "haha yes! good fight"
};

constexpr char const* WIN_EXPERT[] = {
    "Good fight! I've had a little practice haha",
    "gg! Don't feel bad, I've done this a lot",
    "Nice fight. I know my way around a duel :)",
    "gg, I was feeling pretty sharp there",
    "Good one! I'm hard to catch on a good day",
    "haha gg, that went about as planned",
    "Well fought! I've got a few tricks",
    "gg! I do love a good duel",
    "Nice try! I've been practicing haha",
    "Good fight, I was ready for that one",
    "gg :) I know this matchup pretty well",
    "haha, that one went my way. Good fight!"
};

constexpr char const* LOSS_CASUAL[] = {
    "gg, you got me :)",
    "haha well played!",
    "nice one, I'm still learning",
    "gg! I'll get there eventually",
    "oof, good fight!",
    "haha yep, you got me",
    "well played, thanks for the fight",
    "gg :) learned something there",
    "nice! I need more practice lol",
    "ahh so close, gg",
    "good fight! lets go again sometime",
    "you got me, that was fun!"
};

constexpr char const* LOSS_GOOD[] = {
    "gg, you got me",
    "nice fight, well played",
    "ah, good one! gg",
    "gg :) that was close",
    "well played, I slipped up there",
    "nice, you caught me!",
    "good fight, thanks for the duel",
    "haha gg, you had that one",
    "oof, nicely done",
    "gg! thought I had a chance there",
    "well played :) another time",
    "nice one, I'll get you next time"
};

constexpr char const* LOSS_EXPERT[] = {
    "gg, bit of lag on my end haha",
    "nice one, I was testing a new build",
    "gg! wasn't really trying that time :)",
    "well played, my timing was off",
    "haha gg, I was trying something out",
    "nice fight, bit rusty today apparently",
    "gg, missed a button there",
    "well played! I got a little distracted",
    "haha you got me, I wasn't warmed up",
    "gg, that build needs a bit more work",
    "nice one, I gave you that opening :)",
    "good fight! I'll blame my connection haha"
};

constexpr char const* PROMO_GOOD[] = {
    "hey all! finally getting the hang of this :)",
    "hi! things have been clicking for me lately",
    "hello :) feeling a bit more confident these days",
    "hey all, been practicing and it's starting to show",
    "hi! I think I'm finally getting somewhere",
    "hey folks, starting to feel more comfortable now",
    "hello! been getting in some good practice",
    "hi all :) things are making more sense lately",
    "hey, I don't feel quite so lost anymore haha",
    "hiya! finally got the hang of my rotation",
    "hello all, practice is paying off I think",
    "hey :) feeling better about this than I used to"
};

constexpr char const* PROMO_EXPERT[] = {
    "hey all, been putting in some practice lately",
    "hello! feeling pretty sharp these days",
    "hi folks, things have been going well lately",
    "hey, finally got my timing where I want it",
    "hello all, the practice has been paying off",
    "hey! feeling really comfortable with this lately",
    "hi everyone, had some good runs recently",
    "hello :) I've been on a bit of a roll",
    "hey all, everything's been clicking lately",
    "hi! I think I've got my rotation down now",
    "hello folks, feeling good about how things are going",
    "hey, all that practice is starting to pay off"
};

constexpr char const* DECLINE_ROLE[] = {
    "sorry, not confident tanking yet, ask someone else?",
    "hmm, I don't think I'm the right one for that, sorry",
    "I'd rather not tank this one, I'm still getting the hang of it",
    "sorry, healing a dungeon is a bit much for me right now",
    "maybe ask someone else for that role? I'd mess it up, sorry",
    "I'm not ready to hold that role in a dungeon yet, sorry!",
    "better find someone steadier for that, I'm still learning it",
    "sorry, I'd only slow you down in that role, ask another bot?"
};

constexpr Pool JOIN_CASUAL_POOL = { JOIN_CASUAL, sizeof(JOIN_CASUAL) / sizeof(JOIN_CASUAL[0]) };
constexpr Pool JOIN_GOOD_POOL = { JOIN_GOOD, sizeof(JOIN_GOOD) / sizeof(JOIN_GOOD[0]) };
constexpr Pool JOIN_EXPERT_POOL = { JOIN_EXPERT, sizeof(JOIN_EXPERT) / sizeof(JOIN_EXPERT[0]) };
constexpr Pool ACCEPT_CASUAL_POOL = { ACCEPT_CASUAL, sizeof(ACCEPT_CASUAL) / sizeof(ACCEPT_CASUAL[0]) };
constexpr Pool ACCEPT_GOOD_POOL = { ACCEPT_GOOD, sizeof(ACCEPT_GOOD) / sizeof(ACCEPT_GOOD[0]) };
constexpr Pool WIN_CASUAL_POOL = { WIN_CASUAL, sizeof(WIN_CASUAL) / sizeof(WIN_CASUAL[0]) };
constexpr Pool WIN_GOOD_POOL = { WIN_GOOD, sizeof(WIN_GOOD) / sizeof(WIN_GOOD[0]) };
constexpr Pool WIN_EXPERT_POOL = { WIN_EXPERT, sizeof(WIN_EXPERT) / sizeof(WIN_EXPERT[0]) };
constexpr Pool LOSS_CASUAL_POOL = { LOSS_CASUAL, sizeof(LOSS_CASUAL) / sizeof(LOSS_CASUAL[0]) };
constexpr Pool LOSS_GOOD_POOL = { LOSS_GOOD, sizeof(LOSS_GOOD) / sizeof(LOSS_GOOD[0]) };
constexpr Pool LOSS_EXPERT_POOL = { LOSS_EXPERT, sizeof(LOSS_EXPERT) / sizeof(LOSS_EXPERT[0]) };
constexpr Pool PROMO_GOOD_POOL = { PROMO_GOOD, sizeof(PROMO_GOOD) / sizeof(PROMO_GOOD[0]) };
constexpr Pool PROMO_EXPERT_POOL = { PROMO_EXPERT, sizeof(PROMO_EXPERT) / sizeof(PROMO_EXPERT[0]) };
constexpr Pool DECLINE_ROLE_POOL = { DECLINE_ROLE, sizeof(DECLINE_ROLE) / sizeof(DECLINE_ROLE[0]) };
}  // namespace TierLinesText

#endif
