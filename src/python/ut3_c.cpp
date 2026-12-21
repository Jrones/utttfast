#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include "python/ut3.hpp"

#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C" __attribute__((visibility("default")))
#endif


static thread_local std::string last_error;


template <typename F>
static int safely(F what) {
    try {
        what();
        return 1;
    } catch (const std::exception &error) {
        last_error = error.what();
    } catch (...) {
        last_error = "unknown error";
    }
    return 0;
}


struct StateC {
    int32_t board[81];
    int32_t subgames[9];
    int32_t legal[81];
    int32_t subgame;
    int32_t turn;
    int32_t ended;
    int32_t winner;
};

static_assert(sizeof(Thoughts) == 4 * (3 + 3 * 81), "ut3.py expects exactly this layout");

API const char *ut3_error() { return last_error.c_str(); }

API int ut3_setup(int workers, double memory_mb) {
    return safely([&] {
        if (workers < 1 || workers > 256) throw std::invalid_argument("workers must be 1 to 256");
        if (!(memory_mb >= 0)) throw std::invalid_argument("memory_mb can't be negative");
        std::lock_guard guard(office().lock);
        if (workers < (int)office().workers.size()) throw std::runtime_error("set the workers before the bot starts thinking");
        office().wanted_workers = workers;
        office().memory_limit = size_t(memory_mb * 1e6);
    });
}

API void ut3_close() { office().close(); }

API double ut3_memory() {
    std::lock_guard guard(office().lock);
    size_t total = 0;
    for (UT3 *game : office().games)
        if (game->state == UT3::IDLE) total += game->bot.bytes();
    return total / 1e6;
}

API UT3 *ut3_new(const char *path, int looks) {
    UT3 *game = nullptr;
    safely([&] { game = new UT3(path, looks); });
    return game;
}

API void ut3_free(UT3 *game) { delete game; }

API int ut3_move(UT3 *game, int move) { return safely([&] { game->move(move); }); }
API int ut3_undo(UT3 *game) { return safely([&] { game->undo(); }); }
API int ut3_reset(UT3 *game) { return safely([&] { game->reset(); }); }
API int ut3_think(UT3 *game, int looks) { return safely([&] { game->think(looks); }); }
API int ut3_stop(UT3 *game) { return safely([&] { game->stop(); }); }
API int ut3_wait(UT3 *game) { return safely([&] { game->wait(); }); }
API int ut3_busy(UT3 *game) { return game->busy(); }

API void ut3_state(UT3 *game, StateC *to) {
    Board &board = game->board;

    *to = {};
    for (int m = 0; m < 81; m++) {
        int s = m / 9, c = m % 9;
        to->board[m] = ((board.game[X][s] >> c) & 1) - ((board.game[O][s] >> c) & 1);
        to->legal[m] = game->is_legal(m);
    }


    for (int s = 0; s < 9; s++) {
        int won = ((board.game[X][9] >> s) & 1) - ((board.game[O][9] >> s) & 1);
        to->subgames[s] = won ? won : board.is_closed(s) ? 2 : 0;
    }

    to->subgame = board.subgame == 9 ? -1 : board.subgame;
    to->turn = board.turn == X ? 1 : -1;
    to->ended = board.ended();
    to->winner = game->winner();
}

API void ut3_thoughts(UT3 *game, Thoughts *to) {
    std::lock_guard guard(office().lock);
    *to = game->thoughts;

}






