/*
  Phalanx BB - Phalanx XXV's static evaluation on Stockfish 19's bitboards, see phalanx_eval.h and
  docs/how-the-evaluation-is-kept.md. GNU GPL v3 (Copying.txt); derived from Phalanx XXV (C) Dusan Dobes, GPL v2+.

  Port of Phalanx XXV's score_position() (static.c), static_eval() (evaluate.c), pawns(), onepawn(), e_mp(), e_nb(),
  e_rpr() (endgame.c) and see() (genmoves.c) to Stockfish 19's Position. Comments "Phalanx:" quote the original.

  Phalanx works on a 10x12 board B[] (square j = 21 + file + 10 * rank, border squares hold 3). Pass 1 of
  score_position() fills a "power table" P[j] for every square:
      bits 0-4   white pawn / knight / bishop / rook / queen attacks the square (WPM..WQM)
      bits 5-7   number of white attackers (kings not counted), +0x20 per attacker: a carry goes into bit 8
      bits 8-12  the same for black (BPM..BQM), bits 13-15 black count, +0x2000 per attacker
  Here the attack sets per side and type are bitboards and the counts are bit-sliced 4-bit counters, and P[j] is
  rebuilt only for the squares the evaluation reads (Pw()), with the same carry: every white |= mask / += 0x20 comes
  before every black one, so P = (white masks | white count << 5 | black masks << 8) + (black count << 13).
  Pass 2 evaluates white on B and black on a mirrored board (ranks flipped, colours swapped). Here it is a template
  on the side, reading squares through rb<Us>(j), which gives what Phalanx's mirrored board holds, so the code of
  pass 2 keeps Phalanx's 10x12 square numbers and follows the original line by line.
*/

#include "phalanx_eval.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../attacks.h"
#include "../bitboard.h"
#include "../position.h"
#include "../types.h"

namespace Stockfish::Phalanx {

namespace {

using namespace Attacks;

// ---------------------------------------------------------------- Phalanx's constants (phalanx.h, static.c)

constexpr int P_VALUE = 100, N_VALUE = 350, B_VALUE = 350, R_VALUE = 550, Q_VALUE = 1050;
constexpr int CHECKMATE = 30000;
constexpr int ENDMATERIAL = 3000, MIDMATERIAL = 6000;
constexpr int PW = 1, PB = 2;  // Phalanx colours WHITE, BLACK
constexpr int PAWN_ = 0x10, KNIGHT_ = 0x20, BISHOP_ = 0x30, ROOK_ = 0x40, QUEEN_ = 0x50, KING_ = 0x60;
constexpr int WP = PW | PAWN_, WN = PW | KNIGHT_, WB = PW | BISHOP_, WR = PW | ROOK_, WQ = PW | QUEEN_,
              WK = PW | KING_;
constexpr int BP = PB | PAWN_, BN = PB | KNIGHT_, BB = PB | BISHOP_, BR = PB | ROOK_, BQ = PB | QUEEN_,
              BK = PB | KING_;
constexpr unsigned WPM = 0x1, BPM = 0x100;  // the pawn bits of P[] (the other piece bits are now tested on att[][])
constexpr int WSHORT = 1, WLONG = 2, BSHORT = 4, BLONG = 8;
constexpr int FILE_A_ = 1, FILE_B_ = 2, FILE_C_ = 3, FILE_D_ = 4, FILE_E_ = 5, FILE_F_ = 6, FILE_G_ = 7,
              FILE_H_ = 8;
constexpr int sqx(int f, int r) { return 10 + f + 10 * r; }  // f 1..8, r 1..8: A1 = 21
constexpr int A1 = sqx(1, 1), B1 = sqx(2, 1), C1 = sqx(3, 1), D1 = sqx(4, 1), F1 = sqx(6, 1),
              G1 = sqx(7, 1), H1 = sqx(8, 1);
constexpr int A2 = sqx(1, 2), B2 = sqx(2, 2), C2 = sqx(3, 2), D2 = sqx(4, 2), E2 = sqx(5, 2), G2 = sqx(7, 2),
              H2 = sqx(8, 2);
constexpr int A3 = sqx(1, 3), B3 = sqx(2, 3), C3 = sqx(3, 3), D3 = sqx(4, 3), E3 = sqx(5, 3), G3 = sqx(7, 3),
              H3 = sqx(8, 3);
constexpr int C4 = sqx(3, 4), D4 = sqx(4, 4), E4 = sqx(5, 4), F4 = sqx(6, 4), A4 = sqx(1, 4);
constexpr int A5 = sqx(1, 5), D5 = sqx(4, 5), E5 = sqx(5, 5), F5 = sqx(6, 5);
constexpr int A6 = sqx(1, 6), B6 = sqx(2, 6), C6 = sqx(3, 6), E6 = sqx(5, 6), F6 = sqx(6, 6), G6 = sqx(7, 6),
              H6 = sqx(8, 6);
constexpr int A7 = sqx(1, 7), B7 = sqx(2, 7), C7 = sqx(3, 7), F7 = sqx(6, 7), G7 = sqx(7, 7), H7 = sqx(8, 7);
constexpr int A8 = sqx(1, 8), H8 = sqx(8, 8);
constexpr int H9 = 99;

inline int color_(int x) { return x & 3; }
inline int piece_(int x) { return x & 0x7C; }

#include "phalanx_tables.inc"

// tables of the 10x12 board: Phalanx keeps pointers tab = tab_ - 20
template<typename T>
inline int T120(const T* tab_, int j) { return tab_[j - 20]; }
inline int Th(int j) { return Th_[j - 20]; }
inline int Tv(int j) { return Tv_[j - 20]; }
inline int sqcolor(int j) { return sqcolor_[j - 20]; }

// distances (data.c initdist), for all 120 x 120 index pairs as Phalanx's table (0 outside A1..H9)
// Phalanx's tdist has unsigned fields, and some expressions rely on unsigned wrap-around (onepawn():
// "dist[..].max - wtm > 1" is true when max is 0 and wtm 1), so the same type is used here.
struct Dist {
    unsigned taxi, diag, max, min;
};
Dist dist[120 * 120];

// 10x12 <-> 64 squares
int8_t   To64[120];         // -1 on the border
Bitboard Bit120[120];       // the square's bit, 0 on the border
// for a white square s: the ranks above s up to rank 7 (Phalanx's loops stop at j < A8; pawns are never on rank 8)
// on the file of s and beside it (PassedSpan, the passed-pawn test) or only beside it (AdjSpan, minor outposts)
Bitboard PassedSpan[SQUARE_NB], AdjSpan[SQUARE_NB];
uint8_t  To120[SQUARE_NB];  // 21 + file + 10 * rank
// king safety patterns, from Phalanx's own 10x12 steps: KRay[s][i] = the squares from s + RB_dirs[i] on to the edge
// (i < 4 rook lines, i >= 4 bishop lines); KKnight[s] = the squares s + N_moves[i] on the board for the i whose
// king step s + RB_dirs[i] is on the board (Phalanx tests the knight square only inside that test)
Bitboard KRay[SQUARE_NB][8], KKnight[SQUARE_NB];
// pawn neighbour patterns of a square seen from its own side (pass 2's relative board): the squares j +- 1 (NbSide),
// j - 9 / j - 11 (NbBack, supporting pawns), j + 9 / j + 11 (NbFront), j + 19 / j + 21 (NbFront2); off-board steps
// give no bit, as Phalanx's border never holds a pawn
Bitboard NbSide[SQUARE_NB], NbBack[SQUARE_NB], NbFront[SQUARE_NB], NbFront2[SQUARE_NB];
// relative squares whose Phalanx square colour (sqcolor) shares a bit with c (c = a know.bishopcolor value 0..3),
// the four centre squares D3 E3 D4 E4, and the squares with an outpost_ value
Bitboard ColorMatch[4], Centre4, OutpostSq;

// ---------------------------------------------------------------- pawn cache
// Everything of Phalanx's pawn code that depends only on where the pawns stand, kept per thread and found by
// Stockfish's pawn key (updated by every move); the entry holds both pawn bitboards and is used only when they are
// equal, so a key collision cannot change a value. The terms are sums, so splitting each pawn's contribution into
// this pawn-only part and the part computed on every call gives the same total.
struct PawnSide {
    // pass 1 (real colour): Phalanx's pf[] (pawns per file 1..8), lpf / rpf, number of pawns
    int     pf[10];
    uint8_t lpf, rpf, p;
    // pass 2 (relative board of this side)
    Bitboard passed;      // no enemy pawn in front on this or the adjacent files
    Bitboard backward;    // the pawn-only backward test
    Bitboard weak[3];     // ata == 0, -1, -2 (own pawns beside minus enemy pawns attacking; < 1 = "cannot move")
    int      chainMr, chainEr;          // pawn phalanx or chain
    int      outMr;                     // outposts: own pawns beside / behind, enemy pawns attacking
    int      pmpb, qstorm, kstorm;      // the pawn tables
    int      nA4ab, nA4gh;              // pawns on rank 4+ on files a-b / g-h
    // pawn structure (files): doubled files; isolated: the sum of pen = m * (iso + (2 + iso) n + 4 b) + [pf > 1] 2 iso
    // is A + n Bn + b Bb (m = pf if > 1 else 1); isoOpen: isolated files without enemy pawn (the rook part)
    int      nDoubled, isoA, isoBn, isoBb;
    unsigned isoOpen;
};
struct PawnEntry {
    Bitboard wp, bp;
    bool     filled;
    PawnSide side[COLOR_NB];  // [WHITE] / [BLACK]
};
constexpr int PawnTableSize = 1 << 14;
struct PawnTable {
    std::vector<PawnEntry> e = std::vector<PawnEntry>(PawnTableSize);
};
thread_local PawnTable pawnTable;
uint8_t  PhCode[COLOR_NB][PIECE_NB];  // Stockfish piece -> Phalanx code, [WHITE] as is, [BLACK] colours swapped

// ---------------------------------------------------------------- evaluation state of one call

// Phalanx's tknow, same field types (the arithmetic on them must wrap and promote as Phalanx's does)
struct Know {
    short         hung;
    signed char   khung, kshield;
    unsigned char p, n, b, r, q;
    unsigned char kp;
    unsigned char r7r;
    signed char   prune;
    signed char   kstorm, qstorm;
    unsigned char devel;
    unsigned char castling;
    unsigned char bishopcolor, xbishopcolor;
    signed char   worsebm;
    unsigned char lpf, rpf;
};

struct Eval {
    const Position& pos;
    const Piece*    board;
    Bitboard        occ;
    int             side;   // Phalanx colour to move (Phalanx: Color)
    int             Totmat;
    int             mtrl, xmtrl;  // G[Counter].mtrl / xmtrl: material of the side to move / the other side
    int             castlingFlags;  // G[Counter].castling (Phalanx: a set bit = castling impossible)
    int             capturedIn2;    // G[Counter].m.in2

    // attack sets: att[c][1..5] pawn..queen, cnt[c][0..3] bit-sliced number of attackers
    Bitboard att[COLOR_NB][6];
    Bitboard cnt[COLOR_NB][4];

    Know Wknow, Bknow;
    int  wpf[10], bpf[10];
    int  pin[32];
    int  npin;

    explicit Eval(const Position& p) :
        pos(p),
        board(p.piece_array().data()),
        occ(p.pieces()) {}

    // B[j] of the real board, 3 on the border
    int Breal(int j) const {
        int s = To64[j];
        return s < 0 ? 3 : PhCode[WHITE][board[s]];
    }
    // what Phalanx's board of pass 2 holds for side Us: B for white, the mirrored board mB for black
    template<Color Us>
    int rb(int j) const {
        int s = To64[j];
        return s < 0 ? 3 : PhCode[Us][board[Us == WHITE ? s : s ^ 56]];
    }

    void add_count(Color c, Bitboard a) {
        Bitboard c0 = cnt[c][0] & a;
        cnt[c][0] ^= a;
        Bitboard c1 = cnt[c][1] & c0;
        cnt[c][1] ^= c0;
        Bitboard c2 = cnt[c][2] & c1;
        cnt[c][2] ^= c1;
        cnt[c][3] ^= c2;
    }
    unsigned count_on(Color c, Square s) const {
        return unsigned((cnt[c][0] >> s) & 1) | unsigned(((cnt[c][1] >> s) & 1) << 1)
             | unsigned(((cnt[c][2] >> s) & 1) << 2) | unsigned(((cnt[c][3] >> s) & 1) << 3);
    }
    unsigned masks_on(Color c, Square s) const {
        return unsigned((att[c][1] >> s) & 1) | unsigned(((att[c][2] >> s) & 1) << 1)
             | unsigned(((att[c][3] >> s) & 1) << 2) | unsigned(((att[c][4] >> s) & 1) << 3)
             | unsigned(((att[c][5] >> s) & 1) << 4);
    }
    // P[s] as Phalanx's pass 1 leaves it
    unsigned Pw(Square s) const {
        return (masks_on(WHITE, s) | (count_on(WHITE, s) << 5) | (masks_on(BLACK, s) << 8))
             + (count_on(BLACK, s) << 13);
    }
    // P[j] for a 10x12 square; 0 on the border (Phalanx reads it there only where the result does not matter)
    unsigned P(int j) const {
        int s = To64[j];
        return s < 0 ? 0 : Pw(Square(s));
    }

    const PawnEntry* pe = nullptr;
    const PawnEntry& pawn_entry();
    template<Color Us>
    static void fill_side(PawnSide& ps, Bitboard ownReal, Bitboard enemyReal, const PawnSide& enemyPf);

    template<Color C>
    void pass1(int& result, int& endresult);
    template<Color Us>
    void pass2(int& midresult, int& endresult, int mtrl_diff);
    template<Color Us>
    int see(int from, int square) const;

    int score_position();
    int pawns();
    int e_mp();
    int e_nb(int color);
    int e_rpr();
};

int onepawn(int wk, int wp, int bk, int wtm);

// ---------------------------------------------------------------- the pawn cache (see PawnEntry)

template<Color Us>
void Eval::fill_side(PawnSide& ps, Bitboard ownReal, Bitboard enemyReal, const PawnSide& enemyPf) {
    auto           rel = [](Bitboard x) { return Us == WHITE ? x : Bitboard(__builtin_bswap64(x)); };
    const Bitboard oP = rel(ownReal), eP = rel(enemyReal);
    for (Bitboard b = oP; b;)
    {
        const Square   rs    = pop_lsb(b);
        const int      sq    = To120[rs];
        const Bitboard side  = oP & NbSide[rs];
        const Bitboard back  = oP & NbBack[rs];
        const Bitboard front = eP & NbFront[rs];
        if (!(eP & PassedSpan[rs])) ps.passed |= square_bb(rs);
        if (sq <= H3 && (eP & NbFront2[rs]) && !(eP & Bit120[sq + 10]) && !(side | back)) ps.backward |= square_bb(rs);
        const int ata = popcount(side) - popcount(front);
        if (ata < 1) ps.weak[-ata] |= square_bb(rs);
        if ((oP & Bit120[sq - 1]) || back)
        {
            ps.chainMr += sq >= A4 ? 6 : 2;
            ps.chainEr += sq >= A4 ? 4 : 2;
        }
        if (T120(outpost_, sq))
        {
            const int o = T120(outpost_, sq) + (sq == D4);
            if (oP & Bit120[sq - 1]) ps.outMr += 2 * o;
            if (oP & Bit120[sq + 1]) ps.outMr += 2 * o;
            if (back) ps.outMr += 3 * o;
            if (front) ps.outMr -= 3 * o;
        }
        ps.qstorm += T120(qstormtable_, sq);
        ps.kstorm += T120(kstormtable_, sq);
        ps.pmpb += T120(pmpb_, sq);
        if (sq >= A4)
        {
            if (sq % 10 < 3) ps.nA4ab++;
            else if (sq % 10 > 6) ps.nA4gh++;
        }
    }
    const int* pf  = ps.pf;
    const int* xpf = enemyPf.pf;
    for (int i = 1; i != 9; i++)
        if (pf[i])
        {
            if (pf[i] > 1) ps.nDoubled++;
            if (pf[i - 1] == 0 && pf[i + 1] == 0)
            {
                const int m = pf[i] > 1 ? pf[i] : 1;
                ps.isoA += m * isofile[i] + (pf[i] > 1 ? 2 * isofile[i] : 0);
                ps.isoBn += m * (2 + isofile[i]);
                ps.isoBb += m * 4;
                if (xpf[i] == 0) ps.isoOpen |= 1u << i;
            }
        }
}

const PawnEntry& Eval::pawn_entry() {
    const Bitboard wp = pos.pieces(WHITE, PAWN), bp = pos.pieces(BLACK, PAWN);
    PawnEntry&     e  = pawnTable.e[pos.pawn_key() & (PawnTableSize - 1)];
    if (e.filled && e.wp == wp && e.bp == bp) return e;
    e.wp     = wp;
    e.bp     = bp;
    e.filled = true;
    for (Color c : {WHITE, BLACK})
    {
        PawnSide& ps = e.side[c];
        ps           = PawnSide{};
        ps.lpf       = 9;
        for (Bitboard b = c == WHITE ? wp : bp; b;)
        {
            const int i = To120[pop_lsb(b)];
            ps.pf[i % 10]++;
            if (i % 10 < ps.lpf) ps.lpf = uint8_t(i % 10);
            if (i % 10 > ps.rpf) ps.rpf = uint8_t(i % 10);
            ps.p++;
        }
    }
    fill_side<WHITE>(e.side[WHITE], wp, bp, e.side[BLACK]);
    fill_side<BLACK>(e.side[BLACK], bp, wp, e.side[WHITE]);
    return e;
}

// ---------------------------------------------------------------- pass 1: knowledge, mobility, pins, P[]

template<Color C>
void Eval::pass1(int& result, int& endresult) {
    constexpr Color Them = ~C;
    constexpr int   sign = C == WHITE ? 1 : -1;
    Know&           know  = C == WHITE ? Wknow : Bknow;
    Know&           xknow = C == WHITE ? Bknow : Wknow;
    int*            pf    = C == WHITE ? wpf : bpf;

    const Bitboard own = pos.pieces(C), enemy = pos.pieces(Them);
    const Bitboard ownPawns = pos.pieces(C, PAWN), enemyPawns = pos.pieces(Them, PAWN);
    // own pawns with something in front (Phalanx: WP && B[d+10])
    constexpr Direction Down = C == WHITE ? SOUTH : NORTH;
    const Bitboard blockedPawns = ownPawns & shift(occ, Down);
    const Bitboard enemyPawnAtt = pawn_attacks_bb<Them>(enemyPawns);
    const Bitboard enemyQK      = pos.pieces(Them, QUEEN, KING);
    const Bitboard enemyK       = pos.pieces(Them, KING);

    // Phalanx: a pin is an enemy piece hit by a slider whose next piece behind it (same line) is in `behind`
    auto pins = [&](Square s, Bitboard targets, Bitboard behind, PieceType slider) {
        while (targets)
        {
            Square   t = pop_lsb(targets);
            Bitboard x = attacks_bb(slider, t, occ) & line_bb(s, t) & occ & ~square_bb(s);
            if (x & behind)
                pin[npin++] = To120[t];
        }
    };

    // pawns
    {
        const Bitboard east = C == WHITE ? shift(ownPawns, NORTH_EAST) : shift(ownPawns, SOUTH_EAST);
        const Bitboard west = C == WHITE ? shift(ownPawns, NORTH_WEST) : shift(ownPawns, SOUTH_WEST);
        att[C][1] = east | west;
        add_count(C, east);
        add_count(C, west);
        // pf[], lpf, rpf and the number of pawns from the pawn cache
        const PawnSide& ps = pe->side[C];
        std::memcpy(pf, ps.pf, sizeof(ps.pf));
        know.lpf = ps.lpf;
        know.rpf = ps.rpf;
        know.p   = ps.p;
        // Phalanx: if( i>=A6 && B[i+10]==0 ) { Bknow.hung+=4; if(B[i+20]==0||B[i+20]==3) Bknow.hung+=16; }
        constexpr Bitboard far = C == WHITE ? Rank6BB | Rank7BB : Rank1BB | Rank2BB | Rank3BB;
        for (Bitboard b = ownPawns & far; b;)
        {
            const int i = To120[pop_lsb(b)];
            const int f = C == WHITE ? 10 : -10;
            if (Breal(i + f) == 0)
            {
                xknow.hung += 4;
                int b2 = Breal(i + 2 * f);
                if (b2 == 0 || b2 == 3) xknow.hung += 16;
            }
        }
    }
    // knights
    for (Bitboard b = pos.pieces(C, KNIGHT); b;)
    {
        Square   s = pop_lsb(b);
        Bitboard a = attacks_bb<KNIGHT>(s);
        att[C][2] |= a;
        add_count(C, a);
        know.n++;
        int mobi = popcount(a & ~ownPawns & ~enemyPawnAtt);
        result += sign * N_mobi[mobi];
    }
    // bishops
    for (Bitboard b = pos.pieces(C, BISHOP); b;)
    {
        Square   s = pop_lsb(b);
        Bitboard a = attacks_bb<BISHOP>(s, occ);
        att[C][3] |= a;
        add_count(C, a);
        int i = To120[s];
        know.b++;
        if (C == WHITE)
        {
            Wknow.bishopcolor |= sqcolor(i);
            Bknow.xbishopcolor |= 3 - sqcolor(i);
        }
        else
        {
            Bknow.bishopcolor |= 3 - sqcolor(i);
            Wknow.xbishopcolor |= sqcolor(i);
        }
        // = 4 + sum over the 4 rays of (steps) - [own piece or edge] - [edge or own blocked pawn]
        int mobi = popcount(a & ~occ) + popcount(a & own) + 2 * popcount(a & enemy) - popcount(a & blockedPawns);
        result += sign * B_mobi[mobi];
        if (mobi < know.worsebm) know.worsebm = mobi;
        pins(s, a & (pos.pieces(Them, KNIGHT, ROOK) | pos.pieces(Them, QUEEN)), enemyQK, BISHOP);
    }
    // rooks
    for (Bitboard b = pos.pieces(C, ROOK); b;)
    {
        Square   s = pop_lsb(b);
        Bitboard a = attacks_bb<ROOK>(s, occ);
        att[C][4] |= a;
        add_count(C, a);
        if (relative_rank(C, s) == RANK_7) know.r7r += 2;
        know.r++;
        int mobi = popcount(a & ~occ) + popcount(a & enemy);  // = steps - [own piece or edge]
        result += sign * R_mobi[mobi];
        endresult += sign * 2 * R_mobi[mobi];
        pins(s, a & (pos.pieces(Them, KNIGHT, BISHOP) | pos.pieces(Them, QUEEN)), enemyQK, ROOK);
    }
    // queens
    for (Bitboard b = pos.pieces(C, QUEEN); b;)
    {
        Square   s  = pop_lsb(b);
        Bitboard ad = attacks_bb<BISHOP>(s, occ), ao = attacks_bb<ROOK>(s, occ);
        att[C][5] |= ad | ao;
        add_count(C, ad | ao);  // the two sets are disjoint
        if (relative_rank(C, s) >= RANK_6) know.r7r++;
        know.q++;
        // Phalanx: B[d]==BN || ( B[d]==BB && j<4 ) || ( B[d]==BR && j>=4 ), then a king behind
        pins(s, ad & pos.pieces(Them, KNIGHT, ROOK), enemyK, BISHOP);
        pins(s, ao & pos.pieces(Them, KNIGHT, BISHOP), enemyK, ROOK);
    }
}

// ---------------------------------------------------------------- pass 2 (one side, Phalanx's code)

template<Color Us>
void Eval::pass2(int& midresult, int& endresult, int mtrl_diff) {
    constexpr bool white = Us == WHITE;
    Know&          know  = white ? Wknow : Bknow;
    Know&          xknow = white ? Bknow : Wknow;
    const int*     pf    = white ? wpf : bpf;
    const int*     xpf   = white ? bpf : wpf;
    const int      kp    = white ? Wknow.kp : Th(Bknow.kp);
    const int      xkp   = white ? Bknow.kp : Th(Wknow.kp);
    const Dist*    kdist  = dist + 120 * kp;
    const Dist*    xkdist = dist + 120 * xkp;
    // Phalanx's pass-2 board for side Us (B, or the mirrored board for black) as relative bitboards: own pieces
    // are "white" (oP..oK), enemy pieces "black" (eP..eK); has(bb, j) tests 10x12 square j (false on the border),
    // bd(j) is Phalanx's "b[j] != 0" (a piece or the border)
    auto           rel    = [](Bitboard x) { return Us == WHITE ? x : Bitboard(__builtin_bswap64(x)); };
    const Bitboard oP = rel(pos.pieces(Us, PAWN)), oN = rel(pos.pieces(Us, KNIGHT)), oB = rel(pos.pieces(Us, BISHOP)),
                   oR = rel(pos.pieces(Us, ROOK)), oQ = rel(pos.pieces(Us, QUEEN));
    const Bitboard eP = rel(pos.pieces(~Us, PAWN)), eN = rel(pos.pieces(~Us, KNIGHT)),
                   eB = rel(pos.pieces(~Us, BISHOP)), eR = rel(pos.pieces(~Us, ROOK)), eQ = rel(pos.pieces(~Us, QUEEN));
    const Bitboard eAll = rel(pos.pieces(~Us)), rocc = rel(occ), rRQK = rel(pos.pieces(ROOK, QUEEN) | pos.pieces(KING));
    auto           has  = [](Bitboard x, int j) { return (x & Bit120[j]) != 0; };
    auto           bd   = [rocc](int j) { return !Bit120[j] || (rocc & Bit120[j]); };
    (void) eN;
    (void) eB;

    int mr = 0, er = 0;
    int j;

    /* bishop pair */
    if (know.bishopcolor == 3)
    {
        int bb = 18 + 2 * know.worsebm;
        mr += bb;
        er += bb * 2;
    }

    /* rooks on 7th row */
    if (know.r7r > 1)
    {
        if (xkp >= A8)
        {
            er += 12 * know.r7r;
            mr += 5 * know.r7r;
        }
        mr += 10 * know.r7r;
        er += 4 * know.r7r;
        if (know.r7r > 2) mr += know.r7r * know.r7r + 4;
    }

    if (Totmat >= ENDMATERIAL)
    {
        int d = 0;

        /*** play Pc2-c4 (black Pc7-c5) in closed games ***/
        if (has(eP, D5))
        {
            if (has(oP, C4))
            {
                mr += 10;
                if (has(eP, E6) && Breal(D4) == WP) mr += 10;  // Phalanx reads the real board B[D4] here
                if (has(eP, F5)) mr += 15;
            }
            if (has(oP, C2))
            {
                if (bd(C3)) mr -= 7;
                else mr -= 3;
                if (has(oP, E2) || has(oP, E3)) mr -= 5;
                if (has(eP, E6) || has(eP, C6)) mr -= 4;
            }
        }

        /*** development ***/
        if (has(oR, A1) && pf[FILE_A_] != 0) d += 2;
        if (has(oN, B1)) d += 5;
        if (has(oB, C1))
        {
            d += 3;
            if (bd(B2) && bd(D2)) d += 4;
        }
        if (has(oQ, D1)) d++;
        if (has(oB, F1))
        {
            d += 3;
            if (bd(E2) && bd(G2)) d += 4;
        }
        if (has(oN, G1)) d += 5;
        if (has(oR, H1) && pf[FILE_H_] != 0) d += 2;

        know.devel = d;

        /*** central pawns ***/
        if (has(oP, D4) && has(oP, E4))
        {
            if (!has(eP, E5) && !has(eP, D5)) d = 12;
            else d = 6;
            if (has(oP, C4) || has(oP, F4)) d += 4;
            mr += d;
        }

        {
            /*** castling ***/
            int cneed;
            d = 0;
            if (kp % 10 < FILE_D_ || kp % 10 > FILE_E_) cneed = 0;
            else
            {
                cneed = 4;
                if (!pf[FILE_E_]) cneed += 3;
                if (!xpf[FILE_E_]) cneed += 5;
            }

            switch (know.castling)
            {
            case 0 :
                if (bd(F1)) d -= 2 * cneed;
                if (bd(G1)) d -= 2 * cneed;
                if (bd(B1)) d -= cneed;
                if (bd(C1)) d -= cneed;
                if (bd(D1)) d -= cneed;
                break;
            case WSHORT :
                d -= 20;
                if (bd(B1)) d -= cneed;
                if (bd(C1)) d -= cneed;
                if (bd(D1)) d -= cneed;
                break;
            case WLONG :
                d -= 8;
                if (bd(F1)) d -= 2 * cneed;
                if (bd(G1)) d -= 2 * cneed;
                break;
            case (WSHORT | WLONG) :
                if (kp % 10 > FILE_E_)
                {
                    if (!has(oP, G2) && !has(oP, G3)) d -= 10;
                    if (!has(oP, H2) && !has(oP, H3)) d -= 8;
                }
                else if (kp % 10 < FILE_D_)
                {
                    d -= 15;
                    if (!has(oP, B2) && !has(oP, B3)) d -= 10;
                    if (!has(oP, A2) && !has(oP, A3)) d -= 8;
                }
                else
                    d -= 5 * cneed;
                break;
            }

            if (Totmat < 5000) d /= 2;
            mr += d;
        }
    }

    if (mtrl_diff > 0)
    {
        int mtrl_weight = 100;

        if (know.p == 0)
        {
            er += 10 - 2 * dist[kp * 120 + xkp].max;
            if (mtrl_diff + P_VALUE * xknow.p <= N_VALUE) mtrl_weight /= 10;
        }
        else if (know.p == 1 && mtrl_diff == P_VALUE)
        {
            if (know.q || know.r) mtrl_weight /= 2;
            else mtrl_weight /= 4;
        }
        else
        {
            int tbonus = (pp[know.p] - 3 * xknow.q - 2 * xknow.r - xknow.n - xknow.b)
                       * (std::min(mtrl_diff, N_VALUE) / 50 + 2);
            er += tbonus;
            mr += tbonus;
        }

        if (know.b == 1 && xknow.b == 1 && mtrl_diff == (know.p - xknow.p) * P_VALUE
            && know.bishopcolor != know.xbishopcolor)
            mtrl_weight -= 100 * mtrl_weight
                         / (std::max(P_VALUE, mtrl_diff) + 20 * know.p + 250 * know.r + 400 * know.n + 400 * know.q);

        mtrl_weight = 100 - mtrl_weight;
        mr -= mtrl_diff * mtrl_weight / 100;
        er -= mtrl_diff * mtrl_weight / 100;
    }

    /*** pawn structure ***/
    // the pawn-only parts come from the pawn cache (see PawnSide); only the rook part of an open isolated file is
    // counted here, as Phalanx: pen += rfip * (enemy rooks on the file) + (rfip - 2) * xknow.r, times m
    const PawnSide& ps = pe->side[Us];
    {
        int pen = ps.isoA + ps.isoBn * xknow.n + ps.isoBb * know.b;
        if (xknow.r)
            for (unsigned f = ps.isoOpen; f; f &= f - 1)
            {
                const int fi = __builtin_ctz(f);
                const int m  = pf[fi] > 1 ? pf[fi] : 1;
                pen += m * (rfip[fi] * popcount(pos.pieces(~Us, ROOK) & file_bb(File(fi - 1))) + (rfip[fi] - 2) * xknow.r);
            }
        mr += pen - 5 * ps.nDoubled;
        er += pen - 10 * ps.nDoubled;
    }

    /*** pawns ***/
    // Phalanx's per-pawn code, split: the parts that depend only on the pawns are sums kept in the pawn cache; the
    // rest is computed here for the pawns concerned: passed pawns, backward pawns (the rook part), blocked pawns
    // (a piece in front), weak pawns that are not blocked, and pawns on outpost squares (the attacker count)
    {
        const Bitboard blocked = oP & shift(rocc, SOUTH);  // Phalanx: b[sq+10] != 0 (pawns never stand on rank 8)
        for (Bitboard bb = ps.passed; bb;)
        {
            const Square   rs   = pop_lsb(bb);
            const int      sq   = To120[rs];
            const Bitboard side = oP & NbSide[rs];
            const Bitboard back = oP & NbBack[rs];
            int            row    = sq / 10;
            int            abonus = P_advance[row];
            int            ppeval = abonus;

            if (!bd(sq + 10))
            {
                if (row == 8)
                {
                    if (see<Us>(sq, sq + 10) >= 0)
                    {
                        ppeval += 80;
                        abonus /= 2;
                    }
                }
                else if (row == 7 && !bd(sq + 20))
                {
                    if (see<Us>(sq, sq + 10) >= 0 && see<Us>(sq, sq + 20) >= 0)
                    {
                        ppeval += 50;
                        abonus /= 2;
                    }
                }
            }
            else if (has(eAll, sq + 10))
                ppeval /= 2;
            else if (has(eAll, sq + 20))
                ppeval -= ppeval / 4;

            if (back | side) ppeval += abonus;

            for (j = sq - 10; !bd(j) || has(oR, j) || has(eR, j) || has(eQ, j) || has(oQ, j); j -= 10)
                if (has(oR, j)) ppeval += abonus / 2 + 4;
                else if (has(eR, j)) ppeval -= abonus / 2 + 9;

            if (Totmat < ENDMATERIAL)
            {
                int difdis = 2 * xkdist[sq + 10].max - (9 - row);
                if (difdis >= 0) ppeval += 8 + 4 * difdis;
                if (kdist[sq + 10].max < 2) ppeval += abonus;
            }

            er += ppeval;
            mr += ppeval / 2;
        }

        /* backward */
        for (Bitboard bb = ps.backward; bb;)
        {
            const int sq  = To120[pop_lsb(bb)];
            int       pen = 0;
            if (xpf[sq % 10] == 0 && xknow.r)
            {
                pen += (-2 + isofile[sq % 10] / 2) * popcount(pos.pieces(~Us, ROOK) & file_bb(File(sq % 10 - 1)));
                pen += isofile[sq % 10] * xknow.r;
            }
            mr += isofile[sq % 10] + pen / 2;
            er += -15 + pen;
        }

        /* cannot move: blocked pawns */
        for (Bitboard bb = blocked; bb;)
        {
            const int sq = To120[pop_lsb(bb)];
            mr -= (12 - sq / 10);
            er -= (12 - sq / 10);
            if (sq == E2 || sq == D2)
            {
                mr -= 10;
                er -= 8;
            }
            if (know.kstorm && sq % 10 > FILE_E_) mr -= 12;
            else if (know.qstorm && sq % 10 < FILE_D_) mr -= 12;

            if (has(eP, sq + 10) && pf[sq % 10 - 1] == 0 && pf[sq % 10 + 1] == 0)
            {
                mr += 5;
                er += 8;
            }
            int p = 1 + (has(eP, sq + 10));
            if (Totmat < 1500) er -= 6 * p;
            if (sqcolor(sq) & know.bishopcolor)
            {
                if (sq == E4 || sq == D4 || sq == E3 || sq == D3)
                {
                    er -= 7 * p;
                    mr -= 5 * p;
                }
                else
                {
                    er -= 5 * p;
                    mr -= 4 * p;
                }
            }
        }

        /* cannot move: not blocked, ata < 1 (mr += -4 + ata, er += -8 + 2 ata); the square in front is empty: p = 1 */
        {
            const Bitboard w0 = ps.weak[0] & ~blocked, w1 = ps.weak[1] & ~blocked, w2 = ps.weak[2] & ~blocked;
            const int      n0 = popcount(w0), n1 = popcount(w1), n2 = popcount(w2);
            mr -= 4 * n0 + 5 * n1 + 6 * n2;
            er -= 8 * n0 + 10 * n1 + 12 * n2;
            const Bitboard cm = w0 | w1 | w2;
            if (Totmat < 1500) er -= 6 * (n0 + n1 + n2);
            const Bitboard col = cm & ColorMatch[know.bishopcolor];
            const int      nc = popcount(col & Centre4), no = popcount(col & ~Centre4);
            er -= 7 * nc + 5 * no;
            mr -= 5 * nc + 4 * no;
        }

        /* pawn phalanx or chain */
        mr += ps.chainMr;
        er += ps.chainEr;

        if (Totmat >= ENDMATERIAL)
        {
            mr += ps.outMr;
            for (Bitboard bb = oP & OutpostSq; bb;)
            {
                const Square rs = pop_lsb(bb);
                const int    sq = To120[rs];
                const int    o  = T120(outpost_, sq) + (sq == D4);
                // Phalanx indexes the real P[] with the (mirrored) square sq
                // (P & 0x00FF) / 0x20 = white count & 7; (P >> 8) / 0x20 = P >> 13 = black count
                if (white) mr += int(count_on(WHITE, rs) & 7) * 5 * o;
                else mr += int(count_on(BLACK, rs)) * 5 * o;
            }

            if (know.qstorm) mr += ps.qstorm;
            else if (know.kstorm) mr += ps.kstorm;

            mr += ps.pmpb;

            // pawns on rank 4+: files a-b (Phalanx: sq%10 < FILE_C_, < 3), g-h (> FILE_F_, > 6)
            if (know.castling == (WSHORT | WLONG))
            {
                if (kp % 10 > FILE_E_) mr -= 10 * ps.nA4gh;
                else if (kp % 10 < FILE_D_) mr -= 8 * ps.nA4ab;
            }
            else
                mr -= know.devel * ps.nA4ab + (4 + know.devel) * ps.nA4gh;
        }
    }

    /* scan pieces */
    for (Bitboard bbp = pos.pieces(Us) & ~pos.pieces(Us, PAWN); bbp;)  // the pawns are done above
    {
        Square s0 = pop_lsb(bbp);
        int    sq = To120[relative_square(Us, s0)];
        switch ((PhCode[WHITE][board[s0]] & 0x7C) | PW)  // the piece as white (Phalanx's pass 2 sees its own pieces as white)
        {
        case WK :
            er += T120(kepb_, sq);
            if (Totmat >= ENDMATERIAL)
            {
                mr += T120(kmpb_, sq);
                if (has(oP, sq - 1))
                {
                    mr += 3;
                    know.kshield++;
                }
                else if (has(oB, sq - 1))
                {
                    mr += 2;
                    know.kshield++;
                    if (has(oP, sq + 9)) mr += 2;
                }
                if (has(oP, sq + 1))
                {
                    mr += 3;
                    know.kshield++;
                }
                else if (has(oB, sq + 1))
                {
                    mr += 2;
                    know.kshield++;
                    if (has(oP, sq + 11)) mr += 2;
                }
                switch (has(oP, sq + 10) ? WP : has(oB, sq + 10) ? WB : 0)
                {
                case WP :
                    mr += 6;
                    know.kshield += 2;
                    if (has(oP, sq + 9) || has(oP, sq + 11))
                    {
                        mr += 3;
                        know.kshield += 2;
                    }
                    break;
                case WB :
                    mr += 2;
                    know.kshield++;
                    if (has(oP, sq + 9) || has(oP, sq + 11))
                    {
                        know.kshield++;
                        if (has(oP, sq + 20))
                        {
                            mr += 2;
                            know.kshield++;
                        }
                    }
                }
                if (has(oP, sq + 20))
                {
                    know.kshield++;
                    if (has(oP, sq + 19) || has(oP, sq + 21)) know.kshield++;
                }
                if (has(oP, sq + 9))
                {
                    know.kshield++;
                    mr += 4;
                }
                if (has(oP, sq + 11))
                {
                    know.kshield++;
                    mr += 4;
                }
                if (xknow.q || xknow.r >= 2)
                {
                    int file = sq % 10;
                    if (pf[file] == 0) mr -= 6;
                    if (pf[file - 1] == 0) mr -= 3;
                    if (pf[file + 1] == 0) mr -= 3;
                    if (file > FILE_C_ && file < FILE_F_)
                    {
                        if (xpf[file] == 0)
                        {
                            if (pf[file] == 0) mr -= 8;
                            else mr -= 5;
                        }
                    }
                }
            }
            break;
        case WR : {
            int r;
            int mrr = 0, err = 0;
            for (j = sq + 10; !bd(j) || has(rRQK, j); j += 10) {}  // Phalanx: b[j]==0 || b[j]>=ROOK
            r = j / 10;
            if (has(oP, j) && bd(j + 10)) r--;
            mrr = err = frb[r];
            if (xpf[sq % 10] != 0) mrr -= 5;
            if (pf[sq % 10] != 0)
            {
                mrr -= 5;
                if (has(oP, j))
                {
                    if (sq == H1 || sq == H2 || sq == G1)
                        if (kp == F1 || kp == G1)
                        {
                            mrr -= 33;
                            err -= 33;
                        }
                }
            }
            mrr += T120(rmpb_, sq);
            mr += mrr;
            er += err;
            break;
        }
        case WB :
            if (has(eP, sq + 10) || (T120(outpost_, sq) && (has(oP, sq - 9) || has(oP, sq - 11))))
            {
                bool ok = !(eP & AdjSpan[relative_square(Us, s0)]);  // no enemy pawn ahead on the adjacent files
                if (ok)
                {
                    int bonus = 0;
                    if (has(eP, sq + 10)) bonus += 12 * xpf[sq % 10];
                    if (has(eP, sq + 20)) bonus += 8;
                    if (T120(outpost_, sq)) bonus += 10 + 4 * T120(outpost_, sq);
                    if (has(oP, sq - 9)) bonus += 10;
                    if (has(oP, sq - 11)) bonus += 10;
                    mr += bonus;
                    er += bonus / 2;
                }
            }
            if (sq == A7)
            {
                if (has(eP, B6) && see<Us>(A7, B6) < -200)
                {
                    mr -= 140;
                    er -= 140;
                }
            }
            else if (sq == H7)
            {
                if (has(eP, G6) && see<Us>(H7, G6) < -200)
                {
                    mr -= 140;
                    er -= 140;
                }
            }
            if (know.qstorm || know.kstorm)
            {
                static const int bon[16] = {8, 8, 8, 7, 5, 3, 1, 0, -1, -2, -3, -4, -5, -6, -7, -8};
                mr += bon[xkdist[sq].diag];
            }
            mr += T120(bmpb_, sq);
            er += T120(bepb_, sq);
            break;
        case WN :
            if (has(eP, sq + 10) || (T120(outpost_, sq) && (has(oP, sq - 9) || has(oP, sq - 11))))
            {
                bool ok = !(eP & AdjSpan[relative_square(Us, s0)]);  // no enemy pawn ahead on the adjacent files
                if (ok)
                {
                    int bonus = 0;
                    if (has(eP, sq + 10)) bonus += 15 * xpf[sq % 10];
                    if (T120(outpost_, sq)) bonus += 8 + 5 * T120(outpost_, sq);
                    if (has(oP, sq - 9)) bonus += 10;
                    if (has(oP, sq - 11)) bonus += 10;
                    if (sq >= A4 && sq % 10 >= FILE_B_ && sq % 10 <= FILE_G_ && xknow.n == 0
                        && (know.xbishopcolor & sqcolor(sq)) == 0 && (has(oP, sq - 9) || has(oP, sq - 11)))
                    {
                        mr += 8 + 2 * T120(outpost_, sq);
                        er += 15 + 4 * T120(outpost_, sq);
                    }
                    mr += bonus;
                    er += bonus / 2;
                }
            }
            if (sq == A8)
            {
                if (has(eP, A7) && see<Us>(A8, C7) < -200)
                {
                    mr -= 140;
                    er -= 140;
                }
            }
            else if (sq == H8)
            {
                if (has(eP, H7) && see<Us>(H8, F7) < -200)
                {
                    mr -= 140;
                    er -= 140;
                }
            }
            else if (sq == A7)
            {
                if (has(eP, B7))
                    if (has(eP, A6) || has(eP, C6))
                    {
                        mr -= 45;
                        er -= 45;
                    }
            }
            else if (sq == H7)
            {
                if (has(eP, G7))
                    if (has(eP, H6) || has(eP, F6))
                    {
                        mr -= 45;
                        er -= 45;
                    }
            }
            mr += T120(nmpb_, sq);
            if (know.qstorm || know.kstorm)
            {
                static const int bon[8] = {8, 8, 8, 5, 2, -1, -4, -7};
                mr += bon[xkdist[sq].max];
            }
            if (Totmat < ENDMATERIAL)
            {
                int d = std::max(Wknow.rpf, Bknow.rpf) - std::min(Wknow.lpf, Bknow.lpf);
                if (d > 3)
                {
                    if (Totmat - P_VALUE * (Wknow.p + Bknow.p) <= N_VALUE + B_VALUE) er -= 5 * d;
                    else er -= 3 * d;
                }
            }
            er += T120(nepb_, sq);
            break;
        case WQ : {
            if (know.devel >= 8)
                if (sq >= A3) mr -= (2 + know.devel);
            static const int bon[16] = {10, 10, 10, 9, 7, 5, 3, 0, -2, -4, -8, -8, -8, -8, -8, -8};
            int              qb;
            // P >> 8: a black attacker or 8+ white attackers; P & 0x00FF: a white attacker
            const bool attacked = white ? ((att[BLACK][1] | att[BLACK][2] | att[BLACK][3] | att[BLACK][4] | att[BLACK][5]
                                            | cnt[WHITE][3]) & square_bb(Square(To64[sq])))
                                        : ((att[WHITE][1] | att[WHITE][2] | att[WHITE][3] | att[WHITE][4] | att[WHITE][5])
                                           & square_bb(Square(To64[Th(sq)])));
            if (!attacked) qb = bon[xkdist[sq].taxi];
            else qb = -8;
            if (know.qstorm || know.kstorm) mr += 2 * qb;
            else mr += qb;
            er += 3 * qb;
            mr += T120(qmpb_, sq);
            break;
        }
        }
    }

    if (white)
    {
        midresult += mr;
        endresult += er;
    }
    else
    {
        midresult -= mr;
        endresult -= er;
    }
}

// ---------------------------------------------------------------- see() on the board of side Us (genmoves.c)

template<Color Us>
int Eval::see(int from, int square) const {
    int wl[16], bl[16];
    int wn, bn;
    auto b     = [this, from](int j) { return j == from ? 0 : rb<Us>(j); };  // Phalanx: b[from] = 0 meanwhile
    int  fromP = rb<Us>(from);
    int  color = color_(fromP);
    int  i, p;
    int  minwn, minbn;

#define ret(X) return (color == PW ? (X) : -(X))

    wn = bn = 1;
    if (color == PW)
    {
        wl[0] = Values[fromP >> 4];
        bl[0] = Values[b(square) >> 4];
    }
    else
    {
        wl[0] = Values[b(square) >> 4];
        bl[0] = Values[fromP >> 4];
    }

    if (b(square - 9) == WP) wl[wn++] = P_VALUE;
    if (b(square - 11) == WP) wl[wn++] = P_VALUE;
    if (b(square + 9) == BP) bl[bn++] = P_VALUE;
    if (b(square + 11) == BP) bl[bn++] = P_VALUE;

    for (i = 0; i != 8; i++)
        if ((p = b(square + N_moves[i])))
            switch (p)
            {
            case WN :
                wl[wn++] = N_VALUE;
                break;
            case BN :
                bl[bn++] = N_VALUE;
                break;
            }

    wl[minwn = wn] = CHECKMATE;
    bl[minbn = bn] = CHECKMATE;

    for (i = 0; i != 8; i++)
    {
        int step = RB_dirs[i];
        int minw = minwn;
        int minb = minbn;
        int dest = square;
        for (;;)
        {
            dest += step;
            while (b(dest) == 0) dest += step;
            p = b(dest);
            if (p == 3 || piece_(p) == KNIGHT_) break;
            if (i < 4)
            {
                if (piece_(p) == BISHOP_) break;
            }
            else
            {
                if (piece_(p) == ROOK_) break;
            }
            if (p == WK)
            {
                if (dest - step == square)
                {
                    wl[wn] = CHECKMATE;
                    wn++;
                    wl[wn] = CHECKMATE;
                }
                break;
            }
            else if (p == BK)
            {
                if (dest - step == square)
                {
                    bl[bn] = CHECKMATE;
                    bn++;
                    bl[bn] = CHECKMATE;
                }
                break;
            }
            else if (p == WP)
            {
                if (dest - square == 9 || dest - square == 11) continue;
                else break;
            }
            else if (p == BP)
            {
                if (dest - square == -9 || dest - square == -11) continue;
                else break;
            }
            else
            {
                int k;
                int val = Values[p >> 4];
                if (color_(p) == PW)
                {
                    while (wl[minw] <= val) minw++;
                    for (k = wn + 1; k != minw; k--) wl[k] = wl[k - 1];
                    wl[minw] = val;
                    wn++;
                    wl[wn] = CHECKMATE;
                    minw++;
                }
                else
                {
                    while (bl[minb] <= val) minb++;
                    for (k = bn + 1; k != minb; k--) bl[k] = bl[k - 1];
                    bl[minb] = val;
                    bn++;
                    bl[bn] = CHECKMATE;
                    minb++;
                }
            }
        }
    }

    {
        int wi = 0, bi = 0, result = 0;
        int alpha = -CHECKMATE, beta = CHECKMATE;
        if (color == PB)
        {
            result -= wl[wi];
            wi++;
            alpha = result;
        }
        for (;;)
        {
            if (wi == wn) ret(alpha);
            else
            {
                result += bl[bi];
                bi++;
                if (result < beta)
                {
                    if (result < alpha) ret(alpha);
                    beta = result;
                }
            }
            if (bi == bn) ret(beta);
            else
            {
                result -= wl[wi];
                wi++;
                if (result > alpha)
                {
                    if (result > beta) ret(beta);
                    alpha = result;
                }
            }
        }
    }
#undef ret
}

// ---------------------------------------------------------------- score_position() (static.c)

int Eval::score_position() {
    const int WKP = To120[pos.square<KING>(WHITE)], BKP = To120[pos.square<KING>(BLACK)];
    int       midresult, endresult, result, mtrl_diff;
    int       whp, bhp;
    int       i;

    if (Totmat <= (R_VALUE + R_VALUE + P_VALUE))
    {
        switch (Totmat)
        {
        case (B_VALUE + P_VALUE) : {
            int r = e_mp();
            if (r) return 0 + r;  // DRAW is 0 here (Ply 0, DrawScore 0)
            break;
        }
        case (N_VALUE + N_VALUE) :
            if (mtrl == N_VALUE)
                if (capturedIn2 == 0) return 0;
            {
                int nn = popcount(pos.pieces(WHITE, KNIGHT));  // Phalanx counts WN in white's list
                if (nn == 1) return e_nb(PW);
                if (nn == 2) return side == PW ? 0 - (N_VALUE + N_VALUE) : 0 + (N_VALUE + N_VALUE);
                if (nn == 0)
                {
                    nn = popcount(pos.pieces(BLACK, KNIGHT));
                    if (nn == 1) return e_nb(PB);
                    if (nn == 2) return side == PW ? 0 + (N_VALUE + N_VALUE) : 0 - (N_VALUE + N_VALUE);
                }
            }
            break;
        case (R_VALUE + R_VALUE + P_VALUE) :
            if (std::abs(mtrl - xmtrl) == P_VALUE)
            {
                int np = popcount(occ) - 2;  // non-king pieces of both sides
                if (np == 3) return e_rpr();
            }
            break;
        }
    }

    result = midresult = endresult = whp = bhp = npin = 0;
    for (i = 0; i != 10; i++) wpf[i] = bpf[i] = 0;
    std::memset(&Wknow, 0, sizeof(Know));
    std::memset(&Bknow, 0, sizeof(Know));
    std::memset(att, 0, sizeof(att));
    std::memset(cnt, 0, sizeof(cnt));

    Wknow.kp      = WKP;
    Wknow.worsebm = 100;
    Wknow.lpf     = 9;
    Bknow.kp      = BKP;
    Bknow.worsebm = 100;
    Bknow.lpf     = 9;

    pe = &pawn_entry();
    pass1<WHITE>(result, endresult);
    pass1<BLACK>(result, endresult);

    if (Totmat == P_VALUE * (Wknow.p + Bknow.p)) return pawns();

    /*** Scan pinned pieces ***/
    for (i = 0; i != npin; i++)
    {
        int      pini = pin[i];
        unsigned Pp   = P(pini);
        switch (Breal(pini))
        {
        case WQ :
            result -= 50;
            Wknow.hung += 20;
            break;
        case BQ :
            result += 50;
            Bknow.hung += 20;
            break;
        case WN :
        case WB :
        case WR :
            if ((Pp & WPM) == 0)
            {
                Wknow.hung += 6;
                result += -15 * (Pp >> 13);
            }
            else
                result += -6 * (Pp >> 13);
            if (Pp & BPM)
            {
                Wknow.hung += 5;
                result -= 15;
            }
            break;
        case BN :
        case BB :
        case BR :
            if ((Pp & BPM) == 0)
            {
                Bknow.hung += 6;
                result += 15 * ((0x00F0 & Pp) >> 5);
            }
            else
                result += 6 * ((0x00F0 & Pp) >> 5);
            if (Pp & WPM)
            {
                Bknow.hung += 5;
                result += 15;
            }
            break;
        }
    }

    /*** Look for hung pieces & weak pawns ***/
    // only squares where the test below can pass are visited (a superset is enough, the test is unchanged):
    // P & 0xFF00 needs a black attacker or the carry of >= 8 white attackers; P & 0x00FF a white attacker
    const Bitboard anyW = cnt[WHITE][0] | cnt[WHITE][1] | cnt[WHITE][2] | cnt[WHITE][3];
    const Bitboard anyB = cnt[BLACK][0] | cnt[BLACK][1] | cnt[BLACK][2] | cnt[BLACK][3];
    for (Bitboard bb = (pos.pieces(WHITE) ^ pos.pieces(WHITE, KING)) & (anyB | cnt[WHITE][3]); bb;)
    {
        Square   s  = pop_lsb(bb);
        unsigned Pi = Pw(s);
        int      Bi = PhCode[WHITE][board[s]];
        if (Pi & 0xFF00)
        {
            if ((Pi & 0x00FF) == 0 || (hung_m[Bi] & (Pi >> 8)))
                switch (Bi)
                {
                case WP :
                    Wknow.hung += 8;
                    break;
                case WN :
                case WB :
                    whp++;
                    Wknow.hung += 12;
                    break;
                case WR :
                    whp++;
                    Wknow.hung += 14;
                    break;
                case WQ :
                    whp++;
                    Wknow.hung += 16;
                }
            else if ((Pi & WPM) == 0)
            {
                if (Bi == WP) result -= (Pi >> 13) * 5;
                else Wknow.hung += 6;
            }
        }
    }
    for (Bitboard bb = (pos.pieces(BLACK) ^ pos.pieces(BLACK, KING)) & anyW; bb;)
    {
        Square   s  = pop_lsb(bb);
        unsigned Pi = Pw(s);
        int      Bi = PhCode[WHITE][board[s]];
        if (Pi & 0x00FF)
        {
            if ((Pi & 0xFF00) == 0 || (hung_m[Bi] & Pi))
                switch (Bi)
                {
                case BP :
                    Bknow.hung += 8;
                    break;
                case BN :
                case BB :
                    bhp++;
                    Bknow.hung += 12;
                    break;
                case BR :
                    bhp++;
                    Bknow.hung += 14;
                    break;
                case BQ :
                    bhp++;
                    Bknow.hung += 16;
                }
            else if ((Pi & BPM) == 0)
            {
                if (Bi == BP) result += ((Pi >> 5) & 0x7) * 5;
                else Bknow.hung += 6;
            }
        }
    }
    if (whp > 1) Wknow.hung += 8 * whp;
    if (bhp > 1) Bknow.hung += 8 * bhp;

    /*** King safety ***/
    // Phalanx walks the 8 lines from each king square by square and reads P[] on each square. The same tests as
    // bitboard patterns (P's fields: attacker types = att[c][], count & 7 = the bit-sliced cnt[c][0..2]):
    //  * each king step d on the board: += attackers (count & 7); if any attacker and no defender (count & 7 == 0)
    //    += 1, and += 2 more if 2+ attackers (count & 7 >= 2) one of them a queen;
    //  * through an empty king step d, the squares beyond it on that line up to the first piece (that piece
    //    included if it is not the enemy's): += 2 if one of them has no defender and is attacked by an enemy
    //    queen/rook (rook lines) or queen/bishop (bishop lines);
    //  * the knight squares of KKnight[]: += 2 for each not holding an enemy piece, attacked by an enemy knight and
    //    without defender.
    auto kingSafety = [this](Color Us, int kp120) {
        const Color    Them  = ~Us;
        const Square   ks    = Square(To64[kp120]);
        const Bitboard a0 = cnt[Them][0], a1 = cnt[Them][1], a2 = cnt[Them][2];
        const Bitboard noDef = ~(cnt[Us][0] | cnt[Us][1] | cnt[Us][2]);
        const Bitboard steps = attacks_bb<KING>(ks);
        int            k     = popcount(steps & a0) + 2 * popcount(steps & a1) + 4 * popcount(steps & a2);
        const Bitboard bare  = steps & (a0 | a1 | a2) & noDef;
        k += popcount(bare) + 2 * popcount(bare & (a1 | a2) & att[Them][5]);
        const Bitboard notThem = ~pos.pieces(Them);
        const Bitboard empt    = steps & ~occ;
        if (empt)
        {
            const Bitboard rq = noDef & (att[Them][4] | att[Them][5]) & notThem;
            const Bitboard bq = noDef & (att[Them][3] | att[Them][5]) & notThem;
            const Bitboard ra = attacks_bb<ROOK>(ks, occ), ba = attacks_bb<BISHOP>(ks, occ);
            for (int i = 0; i != 8; i++)
            {
                const Bitboard ray = KRay[ks][i];
                if (!(ray & empt)) continue;  // the king step on this line is off the board or occupied
                // the line beyond the step, up to the first piece (the slider attack from the king stops there)
                const Bitboard beyond = (i < 4 ? ra : ba) & ray & ~empt;
                if (beyond & (i < 4 ? rq : bq)) k += 2;
            }
        }
        k += 2 * popcount(KKnight[ks] & notThem & att[Them][2] & noDef);
        return k;
    };
    Wknow.khung += kingSafety(WHITE, Wknow.kp);
    Bknow.khung += kingSafety(BLACK, Bknow.kp);

    if (Totmat >= ENDMATERIAL + Q_VALUE)
    {
        if (Wknow.kp % 10 < FILE_E_ && Bknow.kp % 10 > FILE_E_)
        {
            Wknow.kstorm = 1;
            Bknow.qstorm = 1;
        }
        else if (Wknow.kp % 10 > FILE_E_ && Bknow.kp % 10 < FILE_E_)
        {
            Wknow.qstorm = 1;
            Bknow.kstorm = 1;
        }
    }

    if (Wknow.hung || Bknow.hung)
    {
        int hresult = Bknow.hung - Wknow.hung;
        midresult += hresult;
        endresult += hresult;
    }

    Wknow.castling = (castlingFlags & 3);
    Bknow.castling = (castlingFlags >> 2);

    // Phalanx: P & 0xFF00 = a black attacker, or the carry of 8+ white attackers into bit 8; P & 0x00FF = a white
    // attacker (the count bits are never set without an attacker type)
    {
        const Bitboard attW = att[WHITE][1] | att[WHITE][2] | att[WHITE][3] | att[WHITE][4] | att[WHITE][5];
        const Bitboard hiB  = att[BLACK][1] | att[BLACK][2] | att[BLACK][3] | att[BLACK][4] | att[BLACK][5]
                           | cnt[WHITE][3];
        if (hiB & (square_bb(SQ_G1) | square_bb(SQ_F1))) Wknow.castling |= WSHORT;
        if (hiB & (square_bb(SQ_C1) | square_bb(SQ_D1))) Wknow.castling |= WLONG;
        if (attW & (square_bb(SQ_G8) | square_bb(SQ_F8))) Bknow.castling |= WSHORT;
        if (attW & (square_bb(SQ_C8) | square_bb(SQ_D8))) Bknow.castling |= WLONG;
    }

    /*** PASS 2 ***/
    mtrl_diff = mtrl - xmtrl;
    if (side == PB) mtrl_diff = -mtrl_diff;
    pass2<WHITE>(midresult, endresult, mtrl_diff);
    pass2<BLACK>(midresult, endresult, -mtrl_diff);

    /*** Development ***/
    if (Totmat >= ENDMATERIAL)
    {
        if (side == PW)
        {
            if (Wknow.devel > 1 && Wknow.hung < 10) Wknow.devel -= 2;
        }
        else
        {
            if (Bknow.devel > 1 && Bknow.hung < 10) Bknow.devel -= 2;
        }
        int d = Bknow.devel - Wknow.devel;
        d     = 4 * d + d * std::max(Wknow.devel, Bknow.devel) / 8;
        midresult += d;
    }
    else  /* outside passed pawn */
    {
        int whas = 0, bhas = 0;
        int wrm = Wknow.rpf, wlm = Wknow.lpf, brm = Bknow.rpf, blm = Bknow.lpf;
        if (wlm + 1 < blm && wrm > wlm + 3) whas = blm - wlm;
        else if (blm + 1 < wlm && brm > blm + 3) bhas = wlm - blm;
        if (wrm - 1 > brm && wrm > wlm + 3) whas += wrm - brm;
        else if (brm - 1 > wrm && brm > blm + 3) bhas += brm - wrm;
        endresult += (Oppb[whas] - Oppb[bhas]) * Q_VALUE / (Q_VALUE + Totmat - P_VALUE * (Wknow.p + Bknow.p));
    }

    midresult += (Bknow.khung - Wknow.khung) * 2;

    /*** King danger ***/
    Wknow.khung -= Wknow.kshield / 3;
    Bknow.khung -= Bknow.kshield / 3;
    if (Wknow.khung > 1) midresult -= Wknow.khung * Wknow.khung;
    if (Bknow.khung > 1) midresult += Bknow.khung * Bknow.khung;

    if (Totmat < ENDMATERIAL) result += endresult;
    else if (Totmat > MIDMATERIAL) result += midresult;
    else
        result += (Totmat - ENDMATERIAL) * midresult / (MIDMATERIAL - ENDMATERIAL)
                + (MIDMATERIAL - Totmat) * endresult / (MIDMATERIAL - ENDMATERIAL);

    if (side == PW) return result + 4;  // TEMPO
    else return -result + 4;
}

// ---------------------------------------------------------------- endgame.c

int onepawn(int wk, int wp, int bk, int wtm) {
    constexpr int PWINS = R_VALUE, PDRAWS = 1 - P_VALUE;
    int           wpfile  = wp % 10;
    int           target  = wpfile + 90;
    int           steps   = target / 10 - wp / 10 + (wk > wp && (wk - wp) % 10 == 0) - (wp <= H2);
    const Dist*   tardist = dist + 120 * target;
    int           rookpawn;

    if ((int) (tardist[bk].max) > steps - wtm + 1) return PWINS - steps;

    if (dist[120 * wp + bk].max + wtm + 1 + ((bk - wp) % 9 == 0 || (bk - wp) % 11 == 0)
        <= dist[120 * wp + wk].max + (rookpawn = (wpfile == FILE_A_ || wpfile == FILE_H_)))
        return PDRAWS;

    if (rookpawn)
    {
        if (tardist[bk].max + wtm - 1 > tardist[wk].max && std::abs(wpfile - wk % 10) == 1)
            return PWINS - P_VALUE - 2 * steps;
        return PDRAWS;
    }

    if (wk - wp == 19 || wk - wp == 20 || wk - wp == 21) return PWINS - 4 * steps;
    if (wk - wp == 9 || wk - wp == 10 || wk - wp == 11)
        if (wp > A5 || (wtm != (bk - wk == 20))) return PWINS - 8 * steps;

    if (dist[120 * bk + wp + 10].max == 1 && dist[120 * wk + wp + 10].max - wtm > 1) return PDRAWS;

    if (wp < A7)
    {
        if (bk - wp == 10) return PDRAWS;
        if (wp > A6 && wp < H6)
        {
            if (bk - wp == 20)
            {
                if (wtm && (wk - wp == 1 || wk - wp == -1)) return PWINS;
                else return PDRAWS;
            }
            if (bk - wp == 19 || bk - wp == 21)
            {
                if (!wtm && (wk - wp == 1 || wk - wp == -1)) return PWINS;
                else return PDRAWS;
            }
        }
    }
    else if (bk - wp == 10)
    {
        if (wtm)
        {
            if (wp - wk == 10) return PWINS - 8 * steps;
        }
        else
        {
            if (wp - wk == 9 || wp - wk == 11) return PWINS;
        }
        return PDRAWS;
    }

    if (wp < A6)
    {
        if (bk - wp == 20) return PDRAWS;
        if ((bk - wp == 19 || bk - wp == 21) && bk - wk == 20) return PDRAWS;
    }

    {
        int d;
        int d1 = 120 * (wp + (wp < A5 ? 19 : 9));
        int d2 = 120 * (wp + (wp < A5 ? 21 : 11));
        if (dist[wk + d1].max < dist[wk + d2].max) d = wtm + dist[bk + d1].max - dist[wk + d1].max;
        else if (dist[wk + d1].max > dist[wk + d2].max) d = wtm + dist[bk + d2].max - dist[wk + d2].max;
        else if (dist[bk + d1].max < dist[bk + d2].max) d = wtm + dist[bk + d2].max - dist[wk + d2].max;
        else d = wtm + dist[bk + d1].max - dist[wk + d1].max;

        if (d > 0) return PWINS - P_VALUE - 4 * (steps - d);
        else if (d < 0) return PDRAWS + 20 + 2 * d;
        return 32 * (dist[(wp + 10) * 120 + bk].taxi - dist[(wp + 20) * 120 + wk].taxi);
    }
}

int Eval::pawns() {
    int result;
    int color;
    int wbest = 32, bbest = 32;
    const int WKP = To120[pos.square<KING>(WHITE)], BKP = To120[pos.square<KING>(BLACK)];

    if (Totmat == P_VALUE)
    {
        int wk, wp, bk, wtm;
        wtm = side == PW ? 1 : 0;
        if (pos.pieces(WHITE, PAWN))
        {
            wk     = WKP;
            wp     = To120[lsb(pos.pieces(WHITE, PAWN))];
            bk     = BKP;
            result = onepawn(wk, wp, bk, wtm);
        }
        else
        {
            wk     = Th(BKP);
            wp     = Th(To120[lsb(pos.pieces(BLACK, PAWN))]);
            bk     = Th(WKP);
            wtm    = !wtm;
            result = -onepawn(wk, wp, bk, wtm);
        }
        if (side == PW) return result;
        else return -result;
    }

#define bonus(x) (color == PW ? (x) : -(x))

    result = T120(kbonus_, WKP) - T120(kbonus_, Th(BKP));

    for (color = 1; color != 3; color++)
    {
        int  step  = (color == PW ? 10 : -10);
        int  best  = 32;
        int  pawn  = PAWN_ + color;
        int  xpawn = PAWN_ + (color ^ 3);
        int  xkp   = color == PW ? BKP : WKP;
        int* pf    = (color == PW ? wpf : bpf);
        int  i;

        for (i = 1; i != 9; i++) pf[i] = 0;

        for (Bitboard bb = pos.pieces(color == PW ? WHITE : BLACK, PAWN); bb;)
        {
            int s = To120[pop_lsb(bb)];
            int b, togo;
            int blocks = 0;
            int cannotmove;
            int protected_;
            int stepstosquare;

            pf[s % 10]++;
            if (pf[s % 10] > 1) result -= bonus(8);

            if (Breal(s + step)) cannotmove = 1;
            else
            {
                int f = 0;
                if (Breal(s + step + step + 1) == xpawn) f++;
                if (Breal(s + step + step - 1) == xpawn) f++;
                if (f)
                {
                    if (Breal(s + 1) == pawn) f--;
                    if (Breal(s - 1) == pawn) f--;
                    cannotmove = (f > 0);
                }
                else
                    cannotmove = 0;
            }
            if (cannotmove) result -= bonus(6);

            protected_ = (Breal(s - step - 1) == pawn || Breal(s - step + 1) == pawn);

            if (!protected_)
            {
                int di = dist[120 * xkp + s].max;
                if (cannotmove) b = bonus(32 - 4 * di);
                else b = bonus(16 - 2 * di);
                if (di == 1)
                {
                    if (cannotmove) b += 30;
                    else b += 20;
                }
                result -= b;
            }

            if (Breal(s + step) == xpawn) goto end_passed;
            for (i = s + step + step; Breal(i) != 3; i += step)
            {
                if (Breal(i)) blocks++;
                if (Breal(i) == xpawn || Breal(i - 1) == xpawn || Breal(i + 1) == xpawn) goto end_passed;
            }

            i -= step;
            togo = blocks + std::abs(s - i) / 10;
            b    = bonus(passed[togo]);
            result += b;
            if (protected_) result += b + b;
            stepstosquare = (int) (dist[xkp * 120 + i].max) - togo + (side == color);
            if (stepstosquare > 1)
            {
                result += b + b;
                if (togo < best) best = togo;
            }
            b = dist[xkp * 120 + s + step].max * (12 - togo);
            result += bonus(b);

        end_passed:;
            result += (s / 10 - 4 - color) * 2;
        }
        if (color == PW) wbest = best;
        else bbest = best;
    }
#undef bonus

    if (wbest != 32)
        if (bbest != 32)
        {
            if (wbest - bbest > 2) result += -300 + (bbest - wbest) * 60;
            else if (bbest - wbest > 2) result += 300 + (bbest - wbest) * 60;
            else result += (bbest - wbest) * 40;
        }
        else
            result += (30 - wbest) * 20;
    else if (bbest != 32)
        result -= (30 - bbest) * 20;

    if (mtrl && xmtrl)
    {
        int whas = 0, bhas = 0;
        int wrm = Wknow.rpf, wlm = Wknow.lpf, brm = Bknow.rpf, blm = Bknow.lpf;
        if (wlm + 1 < blm && wrm > wlm + 3) whas = blm - wlm;
        else if (blm + 1 < wlm && brm > blm + 3) bhas = wlm - blm;
        if (wrm - 1 > brm && wrm > wlm + 3) whas += wrm - brm;
        else if (brm - 1 > wrm && brm > blm + 3) bhas += brm - wrm;
        result += Oppb[whas] - Oppb[bhas];
    }

    if (side == PB) result = -result;

    if (mtrl > xmtrl) result += mtrl / 20;
    else if (mtrl < xmtrl) result -= xmtrl / 20;

    return result;
}

int Eval::e_mp() {
    const int WKP = To120[pos.square<KING>(WHITE)], BKP = To120[pos.square<KING>(BLACK)];
    if (mtrl && xmtrl)
    {
        int p;
        // the side with a lone pawn: L[WKP].next / L[BKP].next is its pawn
        if (mtrl == P_VALUE)
        {
            if (side == PW) p = To120[lsb(pos.pieces(WHITE) ^ pos.pieces(WHITE, KING))] / 10;
            else p = 11 - To120[lsb(pos.pieces(BLACK) ^ pos.pieces(BLACK, KING))] / 10;
        }
        else
        {
            if (side == PW) p = -(11 - To120[lsb(pos.pieces(BLACK) ^ pos.pieces(BLACK, KING))] / 10);
            else p = -To120[lsb(pos.pieces(WHITE) ^ pos.pieces(WHITE, KING))] / 10;
        }
        return xmtrl - mtrl + 3 * p;
    }
    else
    {
        int wb, wp, wk, bk;
        if (pos.pieces(WHITE) ^ pos.pieces(WHITE, KING))
        {
            wk = WKP;
            wp = To120[lsb(pos.pieces(WHITE, PAWN))];
            wb = To120[lsb(pos.pieces(WHITE, KNIGHT, BISHOP))];
            if (Breal(wb) == WN)
            {
                if ((Breal(A7) == WP && (Breal(A8) == BK || Breal(B7) == BK))
                    || (Breal(H7) == WP && (Breal(H8) == BK || Breal(G7) == BK)))
                    return xmtrl - mtrl;
                else
                    return 0;
            }
            bk = BKP;
        }
        else
        {
            wk = BKP;
            wp = To120[lsb(pos.pieces(BLACK, PAWN))];
            wb = To120[lsb(pos.pieces(BLACK, KNIGHT, BISHOP))];
            bk = WKP;
            if (Breal(wb) == BN)
            {
                if ((Breal(A2) == BP && (Breal(A1) == WK || Breal(B2) == WK))
                    || (Breal(H2) == BP && (Breal(H1) == WK || Breal(G2) == WK)))
                    return xmtrl - mtrl;
                else
                    return 0;
            }
            wk = Th(wk);
            wp = Th(wp);
            wb = Th(wb);
            bk = Th(bk);
        }

        switch (wp % 10)
        {
        case FILE_A_ :
            break;
        case FILE_H_ :
            wp = Tv(wp);
            wk = Tv(wk);
            wb = Tv(wb);
            bk = Tv(bk);
            break;
        default :
            return 0;
        }

        if (sqcolor(wb) == 1) return 0;

        if (bk > wp)
            if (bk % 10 < FILE_C_ && bk >= A7) return xmtrl - mtrl;
        (void) wk;
    }
    return 0;
}

int Eval::e_nb(int color) {
    const int WKP = To120[pos.square<KING>(WHITE)], BKP = To120[pos.square<KING>(BLACK)];
    int       kdist = 8 * dist[WKP * 120 + BKP].max;
    int       kp    = A1;
    int       npd   = 0;

    if (color == PW)
    {
        for (Bitboard bb = pos.pieces(WHITE) ^ pos.pieces(WHITE, KING); bb;)
        {
            int i = To120[pop_lsb(bb)];
            if (Breal(i) == WN) npd = 2 * dist[120 * i + BKP].taxi;
            else if (Breal(i) == WB)
            {
                if (sqcolor(i) == 1) kp = Th(BKP);
                else kp = BKP;
            }
        }
    }
    else
    {
        for (Bitboard bb = pos.pieces(BLACK) ^ pos.pieces(BLACK, KING); bb;)
        {
            int i = To120[pop_lsb(bb)];
            if (Breal(i) == BN) npd = 2 * dist[120 * i + WKP].taxi;
            else if (Breal(i) == BB)
            {
                if (sqcolor(i) == 1) kp = Th(WKP);
                else kp = WKP;
            }
        }
    }

    if (color == side) return -kdist - npd + T120(nb_, kp);
    else return kdist + npd - T120(nb_, kp);
}

int Eval::e_rpr() {
    int wk, wr, wp, bk, br;
    int result = 0;
    int sstm;
    // the stronger side (more material) has rook + pawn, the other a rook
    Color strong;
    if (mtrl > xmtrl)
    {
        sstm   = 1;
        strong = side == PW ? WHITE : BLACK;
    }
    else
    {
        sstm   = 0;
        strong = side == PW ? BLACK : WHITE;
    }
    wk = To120[pos.square<KING>(strong)];
    bk = To120[pos.square<KING>(~strong)];
    br = To120[lsb(pos.pieces(~strong, ROOK))];
    wr = To120[lsb(pos.pieces(strong, ROOK))];
    wp = To120[lsb(pos.pieces(strong, PAWN))];

    if (Breal(bk) == WK)
    {
        wk = Th(wk);
        wr = Th(wr);
        wp = Th(wp);
        bk = Th(bk);
        br = Th(br);
    }
    if (wp % 10 > FILE_D_)
    {
        wk = Tv(wk);
        wr = Tv(wr);
        wp = Tv(wp);
        bk = Tv(bk);
        br = Tv(br);
    }

    result = wp / 10 - 5;
    if (wp % 10 == FILE_A_) result -= 15;
    result -= 2 * dist[br * 120 + wp].max + 3 * std::abs(br % 10 - wp % 10);

    if (bk > wp)
        switch (wp % 10 - bk % 10)
        {
        case -2 :
            break;
        case -1 :
            result -= 20;
            break;
        case 0 :
            result -= 50;
            break;
        case 1 :
            result -= 40;
            break;
        case 2 :
            if (br % 10 - wp % 10 > 3) result -= 35;
            else result -= std::abs(br % 10 - wp % 10) * 3;
            break;
        default :
            result += 10 * std::abs(wp % 10 - bk % 10);
        }
    else
        result += 5 * (wp / 10 - bk / 10);

    if (wk < wp) result -= 5 * (wp / 10 - wk / 10);
    if (br < wp && (br - wp) % 10 == 0) result -= 20;
    (void) wr;

    if (sstm) return result;
    else return -result;
}

}  // namespace

// ---------------------------------------------------------------- interface

void init() {
    for (int j = 0; j < 120; ++j)
        To64[j] = -1;
    for (int s = 0; s < 64; ++s)
    {
        To120[s]            = uint8_t(21 + (s & 7) + 10 * (s >> 3));
        To64[To120[s]]      = int8_t(s);
        Bit120[To120[s]]    = square_bb(Square(s));
        Bitboard up = 0;
        for (int r = (s >> 3) + 1; r <= RANK_7; ++r)
            up |= rank_bb(Rank(r));
        const Bitboard file = FileABB << (s & 7);
        AdjSpan[s]          = up & (shift(file, EAST) | shift(file, WEST));
        PassedSpan[s]       = AdjSpan[s] | (up & file);
    }
    for (int s = 0; s < 64; ++s)
    {
        KKnight[s] = 0;
        for (int i = 0; i != 8; i++)
        {
            KRay[s][i] = 0;
            for (int d = To120[s] + RB_dirs[i]; To64[d] >= 0; d += RB_dirs[i])
                KRay[s][i] |= square_bb(Square(To64[d]));
            if (To64[To120[s] + RB_dirs[i]] >= 0 && To64[To120[s] + N_moves[i]] >= 0)
                KKnight[s] |= square_bb(Square(To64[To120[s] + N_moves[i]]));
        }
    }
    for (int s = 0; s < 64; ++s)
    {
        const int j  = To120[s];
        NbSide[s]    = Bit120[j - 1] | Bit120[j + 1];
        NbBack[s]    = Bit120[j - 9] | Bit120[j - 11];
        NbFront[s]   = Bit120[j + 9] | Bit120[j + 11];
        NbFront2[s]  = Bit120[j + 19] | Bit120[j + 21];
        for (int c = 0; c < 4; c++)
            if (sqcolor(j) & c) ColorMatch[c] |= square_bb(Square(s));
        if (T120(outpost_, j)) OutpostSq |= square_bb(Square(s));
    }
    Centre4 = square_bb(SQ_D3) | square_bb(SQ_E3) | square_bb(SQ_D4) | square_bb(SQ_E4);
    static const int type[8] = {0, PAWN_, KNIGHT_, BISHOP_, ROOK_, QUEEN_, KING_, 0};
    for (int pc = 0; pc < PIECE_NB; ++pc)
    {
        int c = pc >> 3, t = type[pc & 7];
        PhCode[WHITE][pc] = uint8_t(t ? t | (c ? PB : PW) : 0);
        PhCode[BLACK][pc] = uint8_t(t ? t | (c ? PW : PB) : 0);
    }
    // data.c initdist(): for( i=A1; i!=H9; i++ ) for( j=A1; j!=H9; j++ )
    for (int i = A1; i != H9; i++)
        for (int j = A1; j != H9; j++)
        {
            int fdi = std::abs(i % 10 - j % 10), rdi = std::abs(i / 10 - j / 10);
            dist[120 * i + j].taxi = unsigned(fdi + rdi);
            dist[120 * i + j].diag = unsigned(std::abs(rdi - fdi) + std::max(rdi, fdi));
            dist[120 * i + j].max  = unsigned(std::max(rdi, fdi));
            dist[120 * i + j].min  = unsigned(std::min(rdi, fdi));
        }
}

int evaluate(const Position& pos) {
    Eval e(pos);
    e.side = pos.side_to_move() == WHITE ? PW : PB;
    int wm  = P_VALUE * pos.count<PAWN>(WHITE) + N_VALUE * pos.count<KNIGHT>(WHITE)
           + B_VALUE * pos.count<BISHOP>(WHITE) + R_VALUE * pos.count<ROOK>(WHITE)
           + Q_VALUE * pos.count<QUEEN>(WHITE);
    int bm = P_VALUE * pos.count<PAWN>(BLACK) + N_VALUE * pos.count<KNIGHT>(BLACK)
           + B_VALUE * pos.count<BISHOP>(BLACK) + R_VALUE * pos.count<ROOK>(BLACK)
           + Q_VALUE * pos.count<QUEEN>(BLACK);
    e.mtrl   = e.side == PW ? wm : bm;
    e.xmtrl  = e.side == PW ? bm : wm;
    e.Totmat = wm + bm;
    int cast = 0;
    if (!pos.can_castle(WHITE_OO)) cast |= WSHORT;
    if (!pos.can_castle(WHITE_OOO)) cast |= WLONG;
    if (!pos.can_castle(BLACK_OO)) cast |= BSHORT;
    if (!pos.can_castle(BLACK_OOO)) cast |= BLONG;
    e.castlingFlags = cast;
    e.capturedIn2   = PhCode[WHITE][pos.captured_piece()];

    // evaluate.c static_eval()
    int r50        = 100 - pos.rule50_count();
    int material   = e.mtrl - e.xmtrl;
    int positional = e.score_position();
    if (r50 < 24)
    {
        positional = positional * r50 / 24;
        material   = material * r50 / 24;
    }
    return material + positional;
}

}  // namespace Stockfish::Phalanx
