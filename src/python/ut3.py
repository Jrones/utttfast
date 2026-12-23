"""Ultimate tic tac toe with mcts net c++ built in.

    game = UT3("data/nets/moves2.bin", looks=20000)
    game.move(40) # moves are 0-80: subgame * 9 + cell
    game.move(game.best_move()) # blocking

    game.think() #non-blocking
    while game.busy: ...
    game.move(game.best)

X is 1, O is -1, and X starts.
"""

import atexit
import ctypes
import math
import os
from ctypes import POINTER, Structure, byref, c_char_p, c_double, c_float, c_int, c_int32, c_void_p
from pathlib import Path
from typing import NamedTuple

X, O, DRAWN = 1, -1, 2


class _State(Structure):
    _fields_ = [("board", c_int32 * 81), ("subgames", c_int32 * 9), ("legal", c_int32 * 81), ("subgame", c_int32), ("turn", c_int32), ("ended", c_int32), ("winner", c_int32)]


class _Thoughts(Structure):
    _fields_ = [("best", c_int32), ("eval", c_float), ("solved", c_int32), ("share", c_float * 81), ("score", c_float * 81), ("proven", c_int32 * 81)]


def _cpu_level():
    forced = os.environ.get("UT3_CPU")
    if forced in ("avx512", "avx2"):
        return forced
    try:
        if os.name == "nt":
            has = ctypes.windll.kernel32.IsProcessorFeaturePresent
            avx512, avx2 = has(41), has(40)
        else:
            with open("/proc/cpuinfo") as cpuinfo:
                flags = set(next(line for line in cpuinfo if line.startswith("flags")).split())
            avx512 = {"avx512f", "avx512bw", "avx512dq", "avx512vl"} <= flags
            avx2 = {"avx2", "fma", "bmi2"} <= flags
    except Exception:
        return "avx2"
    if avx512:
        return "avx512"
    if avx2:
        return "avx2"
    raise UT3Error("this CPU doesn't have AVX2, the bot needs at least that")


def _library_file():
    here = Path(__file__).resolve().parent
    ending = ".dll" if os.name == "nt" else ".so"
    if (here / f"ut3_bot_avx2{ending}").exists():
        return here / f"ut3_bot_{_cpu_level()}{ending}"
    file = here.parents[1] / "bin" / f"ut3_bot{ending}"
    if not file.exists():
        raise FileNotFoundError(f"{file} is missing, build it first: run/build_python.bat (or .sh)")
    return file


def _load():
    file = _library_file()
    lib = ctypes.CDLL(str(file))

    def declare(name, returns, *takes):
        function = getattr(lib, name)
        function.restype, function.argtypes = returns, takes

    declare("ut3_error", c_char_p)
    declare("ut3_setup", c_int, c_int, c_double)
    declare("ut3_close", None)
    declare("ut3_memory", c_double)
    declare("ut3_new", c_void_p, c_char_p, c_int)
    declare("ut3_free", None, c_void_p)
    declare("ut3_move", c_int, c_void_p, c_int)
    declare("ut3_think", c_int, c_void_p, c_int)
    for name in ("undo", "reset", "stop", "wait", "busy"):
        declare(f"ut3_{name}", c_int, c_void_p)
    declare("ut3_state", None, c_void_p, POINTER(_State))
    declare("ut3_thoughts", None, c_void_p, POINTER(_Thoughts))
    return lib


class UT3Error(Exception):
    """illegal move, net not found, bot still thinking..."""


_lib = _load()
atexit.register(_lib.ut3_close)


def _check(ok):
    if not ok:
        
        raise UT3Error(_lib.ut3_error().decode(errors="replace"))



class MoveInfo(NamedTuple):
    move: int
    share: float
    score: float | None
    proven: int


class UT3:
    def __init__(self, network_path, looks=20000):
        self._game = None
        self.looks = looks
        self._game = _lib.ut3_new(os.fsencode(network_path), looks)
        _check(self._game)
        self._history = []
        self._refresh()

    def __del__(self):
        if getattr(self, "_game", None):
            _lib.ut3_free(self._game)
            self._game = None

    @staticmethod
    def setup(workers=2, memory_mb=1000):
        """Sum of budget for all games"""
        _check(_lib.ut3_setup(workers, memory_mb))

    @staticmethod
    def memory_mb():
        """How much all games remember right now"""
        return _lib.ut3_memory()

    def _refresh(self):
        self._state = _State()
        _lib.ut3_state(self._game, byref(self._state))

    def _thoughts(self):
        thoughts = _Thoughts()
        _lib.ut3_thoughts(self._game, byref(thoughts))
        return thoughts

    @property
    def board(self):
        """board[subgame][cell]: 1 X, -1 O, 0 empty"""
        cells = list(self._state.board)
        return [cells[s * 9:s * 9 + 9] for s in range(9)]

    @property
    def subgames(self):
        """who won each subgame: 1 X, -1 O, 2 drawn, 0 still open"""
        return list(self._state.subgames)

    @property
    def subgame(self):
        """where you must play, None = anywhere"""
        return None if self._state.subgame < 0 else self._state.subgame

    @property
    def turn(self):
        return self._state.turn

    @property
    def ended(self):

        return bool(self._state.ended)

    @property
    def winner(self):
        """1 X, -1 O, 0 nobody. ended and winner == 0 means draw"""
        return self._state.winner

    @property
    def history(self):
        return list(self._history)

    def legal_moves(self):
        return [move for move, legal in enumerate(self._state.legal) if legal]

    def move(self, move):
        _check(_lib.ut3_move(self._game, move))
        self._history.append(move)
        self._refresh()

    def undo(self):
        """takes back one move and returns it"""
        _check(_lib.ut3_undo(self._game))
        self._refresh()
        return self._history.pop()


    def reset(self):
        _check(_lib.ut3_reset(self._game))
        self._history.clear()
        self._refresh()



    def think(self, looks=None):
        """starts thinking about the current position and returns right away"""
        _check(_lib.ut3_think(self._game, self.looks if looks is None else looks))

    @property
    def busy(self):
        return bool(_lib.ut3_busy(self._game))

    def wait(self):
        _check(_lib.ut3_wait(self._game))

    def stop(self):
        """ends the thinking early. best is then the best it found so far, or None"""
        _check(_lib.ut3_stop(self._game))

    def best_move(self, looks=None):
        """thinks, waits, and returns the move. doesn't play it"""
        self.think(looks)
        self.wait()
        return self.best

    @property
    def best(self):
        """the move it wants to play, None while thinking or if it hasn't thought about this position"""
        best = self._thoughts().best
        return None if best < 0 else best

    @property
    def eval(self):
        """the last verdict: -1 (O wins) to 1 (X wins)"""
        return self._thoughts().eval

    @property
    def solved(self):
        """1 or -1 if X or O has a forced win for sure, else 0"""
        return self._thoughts().solved

    @property
    def heatmap(self):
        """what it thought about every legal move, the most searched one first"""
        t = self._thoughts()
        if t.best < 0:
            return []
        moves = [MoveInfo(m, t.share[m], None if math.isnan(t.score[m]) else t.score[m], t.proven[m]) for m in self.legal_moves()]
        return sorted(moves, key=lambda info: -info.share)
