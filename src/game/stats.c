// stats.c -- what each player did in the match, and the screens that tell it (the name is invented)

#include "game.h"
#include "hud.h"
#include "libc.h"
#include "player.h"

#define COLUMN_2    200                         // on the screen, in pixels
#define ROW_2       200

sStats g_stats;

/* Forgets what has happened to a ball. */
void Ball_ResetFlags(sBall *ball) {
    ball->flags2 = 0;
    ball->flags = BALL_ENABLED;
}

void Stats_Clear(void) {
    memset(&g_stats, 0, sizeof(g_stats));
}

/* Forgets what the two players of a team did in the rally. (invented name) */
void Stats_ClearTeamActions(int team) {
    int i;

    for (i = team * 2; i < team * 2 + 2; i++) {
        g_stats.players[i].didBlock = FALSE;
        g_stats.players[i].didAttack = FALSE;
        g_stats.players[i].didPickUp = FALSE;
        g_stats.players[i].didServe = FALSE;
    }
}

/* How well a player did, in one number: the sum of what sPlayerStats counts, from numServes to pickUpsLost,
 * each with its weight. (invented name) */
static f32 Stats_RatePlayer(int player) {
    f32 total = 0.0f;
    f32 *weights = g_aiTable->statWeights;
    int *stats = &g_stats.players[player].numServes;
    int i;

    for (i = 0; i < NUM_STAT_WEIGHTS; i++) {
        total += stats[i] * weights[i];
    }
    return total;
}

/* Writes the statistics of a team in the table of HUD_TEAM_STATS. The place on the screen is not used.
 * (invented name) */
static void Stats_WriteTeam(int x, int y, int team) {
    int player1 = team * 2;
    int player2 = team * 2 + 1;
    int best;
    int setsWon = 0;
    int i;

    if (Stats_RatePlayer(player1) < Stats_RatePlayer(player2)) {
        best = player2;
    } else {
        best = player1;
    }
    for (i = 0; i < g_match.set + 1; i++) {
        if (g_match.scores[i].points[team] > g_match.scores[i].points[1 - team]) {
            setsWon++;
        }
    }
    Hud_SetTeamResults(team, g_match.scores[g_match.set].points[team], setsWon, g_stats.streaks[team].longest,
                       g_stats.players[player1].attacksWon + g_stats.players[player2].attacksWon,
                       g_stats.players[player1].attacksLost + g_stats.players[player2].attacksLost,
                       g_stats.players[player1].numAttacks + g_stats.players[player2].numAttacks, best);
}

/* Writes the statistics of a player in the table of HUD_PLAYER_STATS. The place on the screen is not used.
 * (invented name) */
static void Stats_WritePlayer(int x, int y, int player) {
    Hud_SetPlyrResults(player, g_stats.players[player].servesWon, g_stats.players[player].servesLost,
                       g_stats.players[player].numServes, g_stats.players[player].attacksWon,
                       g_stats.players[player].attacksLost, g_stats.players[player].numAttacks,
                       g_stats.players[player].blocksWon, g_stats.players[player].blocksLost,
                       g_stats.players[player].numBlocks, g_stats.players[player].pickUpsWon,
                       g_stats.players[player].pickUpsLost, g_stats.players[player].numPickUps);
}

/* Writes the statistics of the two teams in the table of HUD_TEAM_STATS. (invented name) */
void Stats_WriteTeams(void) {
    Stats_WriteTeam(0, 0, 0);
    Stats_WriteTeam(COLUMN_2, 0, 1);
}

/* Writes the statistics of the four players in the table of HUD_PLAYER_STATS, and marks who was the best.
 * (invented name) */
void Stats_WritePlayers(void) {
    int best = 0;
    f32 bestTotal;
    int i;

    Stats_WritePlayer(0, 0, 0);
    Stats_WritePlayer(COLUMN_2, 0, 1);
    Stats_WritePlayer(0, ROW_2, 2);
    Stats_WritePlayer(COLUMN_2, ROW_2, 3);
    bestTotal = Stats_RatePlayer(best);
    for (i = 1; i < MAX_PLAYERS; i++) {
        if (bestTotal < Stats_RatePlayer(i)) {
            best = i;
            bestTotal = Stats_RatePlayer(best);
        }
    }
    Hud_MarkBestPlayer(best);
}
