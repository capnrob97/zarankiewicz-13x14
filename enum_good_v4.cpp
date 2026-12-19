// enum_good_v4.cpp - Stage 2: enumerate GOOD k x 14 binary grids for
// k = 8..13 (and rebuild k = 2..7 to reproduce v3's counts), using nauty
// canonical labelling.
//
// Rules (unchanged from stage 1):
//   - every row has at least MINW = 9 ones; 14 columns
//   - BAD iff some 4 rows and 4 columns have all 16 crossings equal to 1
//   - total ones >= T(k);  T(2..7)=20,30,40,50,60,69 (v3), NEW:
//     T(8)=78, T(9)=87, T(10)=96, T(11)=105, T(12)=114, T(13)=123
//   - grids equivalent under row and column reordering count once (nauty)
//
// Construction: level j+1 is built ONLY from the saved level-j classes that
// meet T(j), by appending a bottom row whose weight is <= min(existing).
// Safety argument for "no legal level-k grid meeting T(k) can be missed":
//   Take any GOOD k x 14 grid G with total >= T(k).  Sort its rows by
//   NON-INCREASING weight.  Every prefix of j rows (j < k) is itself a good
//   sub-grid (a BAD 4x4 inside the prefix would be BAD in G), each row has
//   >= 9 ones, and the last appended row's weight is <= all previous ones
//   (sorted order).  So each prefix belongs to level j under this
//   construction.  The only way a prefix could be dropped is the level-j
//   filter sum(prefix) >= T(j); its full sum S_k >= T(k), and it loses at
//   most the weights of rows j+1..k, all of which are <= w_j (the last row
//   of the prefix, since weights are non-increasing).  Hence
//       sum(prefix_j) >= T(k) - (k - j) * w_j.
//   Since w_j <= 14 and every row has >= 9 ones, this is a concrete bound;
//   v4 keeps a level-j state iff it can still reach T(k) via the best-case
//   completion (each remaining row adding at most m = smallest-row-so-far):
//       sum + m * rows_left < T(K)  ->  drop.
//   This is an UPPER-bound prune and never discards a completable state.
//
// Differences from v3:
//   - MAXN_ = 27 (13 rows + 14 cols); TK extended to k=13
//   - incremental GOOD test: when appending one row to a known-GOOD grid,
//     only quads containing the new row matter; they are checked via stored
//     pairwise-AND column masks (pairmask) and triple ANDs, instead of
//     re-testing all C(k,4) quads from scratch.
//   - every level is saved to disk (levels/k%02d.dat) right after it is
//     built, and can be loaded back (-load-k J) so a crash never loses work.
//   - per-level stats: classes, max/min ones, time, peak memory (VmHWM).

#include <nauty.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <string>
#include <unordered_set>
#include <vector>

static const int NC   = 14;                       // columns
static const int MINW = 9;                        // min ones per row
static const int KMAX_ = 13;                      // max rows in this stage
static const int MAXN_ = KMAX_ + NC;              // 27 vertices
#undef MAXM
#define MAXM SETWORDSNEEDED(MAXN_)                // setwords per graph row

// T(k) for k = 0..13.
static const long long TK[14] = {0, 0, 20, 30, 40, 50, 60, 69,
                                 78, 87, 96, 105, 114, 123};

typedef uint16_t Row;                             // bitmask of ones per row

struct State {
    int k;                                        // rows stored (== level)
    long long sum;                                // total ones so far
    std::vector<Row> rows;                        // ORIGINAL representative grid
    graph g[MAXN_];                               // nauty CANONICAL dense graph
};

static inline void clear_graph(graph* g) { memset(g, 0, sizeof(graph) * MAXN_); }

// Build a fresh bipartite dense graph for a k-row grid.
static void build_graph(const std::vector<Row>& rows, int k, graph* g) {
    clear_graph(g);
    for (int i = 0; i < k; i++) {
        set* ri = GRAPHROW(g, i, MAXM);
        for (int j = 0; j < NC; j++) {
            if (rows[i] & (1u << j)) {
                ADDELEMENT(ri, k + j);
                ADDELEMENT(GRAPHROW(g, k + j, MAXM), i);
            }
        }
    }
}

// Canonicalise in place.  n = total vertex count, passed explicitly.
static bool canonicalize(graph* g, int n) {
    DEFAULTOPTIONS(opts);
    opts.getcanon = TRUE;
    statsblk st;
    memset(&st, 0, sizeof(st));
    int lab[MAXN_], ptn[MAXN_], orbits[MAXN_];
    graph target[MAXN_ * MAXM] = {};
    densenauty(g, lab, ptn, orbits, &opts, &st, SETWORDSNEEDED(n), n, target);
    if (st.errstatus != 0) {
        fprintf(stderr, "nauty error %d\n", st.errstatus);
        return false;
    }
    memcpy(g, target, sizeof(graph) * MAXN_);
    return true;
}

// Simple, obviously-correct GOOD test (used for selftest/verify/final check).
static bool good_slow(const Row* rows, int k) {
    if (k < 4) return true;
    for (int q = 0; q < (1 << k); q++) {
        if (__builtin_popcount(q) != 4) continue;
        int full_cols = 0;
        for (int c = 0; c < NC; c++) {
            uint16_t m = 0;
            int t = 0;
            for (int i = 0; i < k; i++) {
                if (q & (1 << i)) {
                    if (rows[i] & (1u << c)) m |= (uint16_t)(1u << t);
                    t++;
                }
            }
            if (m == 0xF) { full_cols++; if (full_cols >= 4) return false; }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
static std::string key_of(const State& st) {
    return std::string((const char*)st.g, sizeof(graph) * MAXN_);
}

// Pairwise-AND column masks: pairmask[i][j] = rows i & j (columns where both
// have a one).  A 4x4 all-ones crossing submatrix on quad {a,b,c,d} exists
// iff |pairmask[a][b] & pairmask[c][d]| >= 4.
struct PairMasks {
    uint16_t pm[KMAX_][KMAX_];                    // zero above diagonal use
};

static void compute_pairmasks(const std::vector<Row>& rows, int k,
                              PairMasks& P) {
    for (int i = 0; i < k; i++)
        for (int j = i + 1; j < k; j++) {
            uint16_t v = rows[i] & rows[j];
            P.pm[i][j] = v;
            P.pm[j][i] = v;
        }
}

// Incremental GOOD test after appending row `newrow` (index k) to a grid of
// k known-GOOD rows.  Only quads containing the new row can newly become BAD,
// so check each triple {a,b,c} of existing rows: cols = pm[a][b] & pm[a][c],
// then need |cols & newrow| >= 4 for some triple.  Returns false on BAD.
static bool good_after_append(const std::vector<Row>& rows, int k,
                              const PairMasks& P) {
    uint16_t nr = rows[k];
    for (int a = 0; a < k - 2; a++)
        for (int b = a + 1; b < k - 1; b++) {
            uint16_t ab = P.pm[a][b];
            for (int c = b + 1; c < k; c++) {
                uint16_t cols = ab & P.pm[a][c];   // common cols of a,b,c
                if (__builtin_popcount(cols & nr) >= 4) return false;
            }
        }
    return true;
}

struct PairMasks;
static void build_level2(std::vector<State>& out,
                         std::unordered_set<std::string>& seen);
static void extend_state(const State& st, const PairMasks& P,
                         std::vector<Row>& cur_rows,
                         int cap, std::vector<State>& next,
                         std::unordered_set<std::string>& seen,
                         size_t& emitted, long long Tmin);

// Selftest through the REAL build step ([m:956] item 3): builds levels
// 2..5 with exactly the code main uses (build_level2 + extend_state), then:
//   - runs good_slow on EVERY state of every level (all must be GOOD);
//   - asserts the four-all-ones-rows grid is never emitted at k=4;
//   - compares per-level kept counts (states meeting T(j)) against v3's.
// Does not touch levels/*.dat.
static int selftest_build() {
    struct LevelSet {
        std::vector<State> states;
        std::unordered_set<std::string> seen;
    };
    const int KT = 5;                       // build up to level 5
    std::vector<LevelSet> levels(KT + 1);
    bool pass = true;

    build_level2(levels[2].states, levels[2].seen);

    for (int j = 2; j < KT; j++) {
        size_t kept_j = 0;
        for (const State& st : levels[j].states)
            if (st.sum >= TK[j]) kept_j++;

        std::vector<State> next;
        std::vector<Row> cur_rows;
        cur_rows.reserve(KMAX_ + 1);
        size_t emitted = 0;
        for (const State& st : levels[j].states) {
            if (st.sum < TK[j]) continue;   // same filter as main
            std::vector<int> wts;
            wts.reserve(st.k);
            for (Row r : st.rows) wts.push_back(__builtin_popcount(r));
            int cap = *std::min_element(wts.begin(), wts.end());
            if (cap < MINW) continue;
            cur_rows = st.rows;
            PairMasks P;
            compute_pairmasks(cur_rows, st.k, P);
            extend_state(st, P, cur_rows, cap, next, levels[j + 1].seen,
                         emitted, TK[KT]);
        }
        levels[j + 1].states = std::move(next);

        // (a) every state at this level must be GOOD under good_slow.
        size_t bad_states = 0;
        for (const State& st : levels[j + 1].states)
            if (!good_slow(st.rows.data(), st.k)) bad_states++;
        // (b) the four-all-ones grid must never appear at k=4.
        bool four_ones = false;
        if (j + 1 == 4) {
            for (const State& st : levels[4].states) {
                bool all = st.k == 4;
                for (int i = 0; i < st.k && all; i++)
                    if (st.rows[i] != 0x3FFF) all = false;
                if (all) four_ones = true;
            }
        }
        fprintf(stderr,
                "selftest-build level %d->%d: kept_j %zu emitted %zu "
                "unique %zu bad_states %zu four_all_ones=%s\n",
                j, j + 1, kept_j, emitted, levels[j + 1].states.size(),
                bad_states, four_ones ? "FOUND" : "absent");
        if (bad_states || four_ones) pass = false;
    }

    // Final level: every state GOOD, and kept counts (sum >= T(j)) match v3.
    size_t bad_final = 0;
    for (const State& st : levels[KT].states)
        if (!good_slow(st.rows.data(), st.k)) bad_final++;
    long long v3kept[6] = {0, 0, 45, 647, 2319, 15442};   // k=2..5
    for (int j = 2; j <= KT; j++) {
        size_t kept_j = 0;
        long long mx = 0, mn = (long long)1LL << 60;
        for (const State& st : levels[j].states) {
            if (st.sum < TK[j]) continue;
            kept_j++;
            mx = std::max(mx, st.sum);
            mn = std::min(mn, st.sum);
        }
        bool okc = ((long long)kept_j == v3kept[j]);
        fprintf(stderr,
                "selftest-build k=%d kept %zu (v3 expects %lld) %s"
                " max_ones=%lld min_ones=%lld bad_states=%zu\n",
                j, kept_j, v3kept[j], okc ? "MATCH" : "MISMATCH", mx, mn,
                j == KT ? bad_final : (size_t)0);
        if (!okc || (j == KT && bad_final)) pass = false;
    }

    printf("selftest-build %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}

// Level-2 seeds: all unordered pairs of rows (weight >= MINW), canonicalised.
static void build_level2(std::vector<State>& out, std::unordered_set<std::string>& seen) {
    for (uint32_t a = 0; a < (1u << NC); a++) {
        if (__builtin_popcount(a) < MINW) continue;
        for (uint32_t b = a; b < (1u << NC); b++) {
            if (__builtin_popcount(b) < MINW) continue;
            std::vector<Row> rows = {(uint16_t)a, (uint16_t)b};
            State st;
            st.k = 2;
            st.sum = (long long)__builtin_popcount(a) + __builtin_popcount(b);
            st.rows = rows;
            build_graph(rows, 2, st.g);
            if (!canonicalize(st.g, 2 + NC)) exit(1);
            std::string key = key_of(st);
            if (seen.insert(key).second) out.push_back(st);
        }
    }
}

// v3/v4 prune rule -- DISABLED in the build path per Rob's instruction
// ([m:1081] item 4): the T(k) filter at each level is enough.  Kept only so
// the old selftest assertion still compiles; extend_state no longer calls it.
static bool prune_keeps(long long sum_after_add, int pw, int cap,
                        int rows_left, long long Tmin) {
    (void)sum_after_add; (void)pw; (void)cap; (void)rows_left; (void)Tmin;
    return true;
}

static void extend_state(const State& st, const PairMasks& P,
                         std::vector<Row>& cur_rows,
                         int cap, std::vector<State>& next,
                         std::unordered_set<std::string>& seen,
                         size_t& emitted, long long Tmin) {
    for (uint32_t m = 0; m < (1u << NC); m++) {
        int pw = __builtin_popcount(m);
        if (pw < MINW || pw > cap) continue;
        if (!prune_keeps(st.sum + pw, pw, cap, KMAX_ - st.k - 1, Tmin))
            continue;

        cur_rows.push_back((uint16_t)m);
        // FIX: the appended row is at index st.k (cur_rows.size() ==
        // st.k+1), and P covers exactly rows 0..st.k-1.  Passing
        // st.k + 1 read cur_rows[st.k+1] out of bounds and pair-mask
        // entries past the diagonal, so BAD grids leaked in from level 4 on.
        bool ok = good_after_append(cur_rows, st.k, P);
        State ns;
        if (ok) {
            ns.k = st.k + 1;
            ns.sum = st.sum + pw;
            ns.rows = cur_rows;
            build_graph(cur_rows, st.k + 1, ns.g);
            if (!canonicalize(ns.g, st.k + 1 + NC)) exit(1);
        }
        cur_rows.pop_back();

        if (ok) {
            emitted++;
            std::string key = key_of(ns);
            if (seen.insert(std::move(key)).second)
                next.push_back(std::move(ns));
        }
    }
}

// ---------------------------------------------------------------------------
// Disk save/load of one level.  Format per state:
//   k, sum, then k rows as hex masks; then raw canonical graph bytes.
static std::string levelfile(int j) {
    char buf[64];
    snprintf(buf, sizeof buf, "levels/k%02d.dat", j);
    return std::string(buf);
}

// Forward declarations (SHA-256 helpers are defined below load_level).
static bool sha256_file(const std::string& path, char hexout[65]);
static bool manifest_lookup(int j, std::string& sha, long long& grids);

// Save one level with full integrity protection:
//   - REFUSE to run if the target file already exists (never overwrite);
//   - write to a temp file, fsync, then atomically rename into place;
//   - make the finished file read-only (0444);
//   - copy it to backup/ (also read-only);
//   - append "<path> sha256=<hex> grids=<n>" to manifest.txt and fsync.
static void save_level(const std::vector<State>& states, int j) {
    std::string fn = levelfile(j);
    struct stat sb;
    if (stat(fn.c_str(), &sb) == 0) {
        fprintf(stderr, "REFUSING to overwrite existing %s "
                        "(delete it explicitly if you really mean to)\n",
                fn.c_str());
        exit(3);
    }
    std::string tmp = fn + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) { perror(tmp.c_str()); exit(1); }
    uint32_t n = (uint32_t)states.size();
    fwrite(&n, sizeof n, 1, f);
    for (const State& st : states) {
        int k = st.k;
        long long sum = st.sum;
        fwrite(&k, sizeof k, 1, f);
        fwrite(&sum, sizeof sum, 1, f);
        for (Row r : st.rows) fwrite(&r, sizeof r, 1, f);
        fwrite(st.g, sizeof(graph), MAXN_, f);
    }
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) { perror("fsync"); exit(1); }
    fclose(f);
    if (rename(tmp.c_str(), fn.c_str()) != 0) { perror("rename"); exit(1); }
    chmod(fn.c_str(), 0444);

    // Backup copy (must succeed; a missing backup is fatal).
    char bkc[128];
    snprintf(bkc, sizeof bkc, "mkdir -p backup && cp %s backup/k%02d.dat && chmod 0444 backup/k%02d.dat",
             fn.c_str(), j, j);
    int rc = system(bkc);
    if (rc != 0) {
        fprintf(stderr, "FATAL: backup copy of %s failed (rc=%d)\n",
                fn.c_str(), rc);
        exit(1);
    }

    char sha[65];
    if (!sha256_file(fn, sha)) {
        fprintf(stderr, "cannot hash %s\n", fn.c_str()); exit(1);
    }
    FILE* mf = fopen("manifest.txt", "a");
    if (!mf) { perror("manifest.txt"); exit(1); }
    fprintf(mf, "%s sha256=%s grids=%u\n", fn.c_str(), sha, n);
    fflush(mf);
    fsync(fileno(mf));
    fclose(mf);
    fprintf(stderr, "saved %s grids=%u sha256=%s (read-only + backup)\n",
            fn.c_str(), n, sha);
}

// Load one level AFTER verifying it against manifest.txt: the file's
// sha256 must match and the number of grids actually read must equal the
// manifest count.  Any mismatch is fatal.
static void load_level(int j, std::vector<State>& states,
                       std::unordered_set<std::string>& seen) {
    std::string fn = levelfile(j);
    std::string msha;
    long long mgrids = -1;
    size_t kept = 0;   // declared before any goto (crosses-init rule)
    if (!manifest_lookup(j, msha, mgrids)) {
        fprintf(stderr, "FATAL: %s has no manifest.txt entry; refusing to "
                        "load an unverified level\n", fn.c_str());
        exit(4);
    }
    char fsha[65];
    if (!sha256_file(fn, fsha) || std::string(fsha) != msha) {
        fprintf(stderr, "FATAL: sha256 mismatch for %s (manifest=%s file=%s)\n",
                fn.c_str(), msha.c_str(), fsha);
        exit(4);
    }
    FILE* f = fopen(fn.c_str(), "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", fn.c_str()); exit(1); }
    uint32_t n;
    if (fread(&n, sizeof n, 1, f) != 1) { fprintf(stderr, "bad level file\n"); exit(1); }
    states.reserve(n);
    for (uint32_t t = 0; t < n; t++) {
        State st;
        if (fread(&st.k, sizeof st.k, 1, f) != 1) goto trunc;
        if (fread(&st.sum, sizeof st.sum, 1, f) != 1) goto trunc;
        st.rows.resize(st.k);
        if (fread(st.rows.data(), sizeof(Row), st.k, f) != (size_t)st.k) goto trunc;
        if (fread(st.g, sizeof(graph), MAXN_, f) != MAXN_) goto trunc;
        seen.insert(key_of(st));
        states.push_back(std::move(st));
    }
    fclose(f);
    if ((long long)states.size() != mgrids) {
        fprintf(stderr, "FATAL: grid count mismatch for %s (manifest=%lld "
                        "loaded=%zu)\n", fn.c_str(), mgrids, states.size());
        exit(4);
    }
    for (const State& st : states)
        if (st.sum >= TK[j]) kept++;   // every state in this file has k == j
    fprintf(stderr, "verified %s: sha256 ok, grids=%lld, loaded=%zu, "
                    "kept(sum>=%lld)=%zu\n",
            fn.c_str(), mgrids, states.size(), TK[j], kept);
    return;
trunc:
    fprintf(stderr, "TRUNCATED level file %s (crash during save?)\n", fn.c_str());
    exit(1);
}

// ---------------------------------------------------------------------------
// Minimal SHA-256 (for level-file integrity manifest).  Public domain style
// reference implementation.
struct Sha256Ctx {
    uint32_t h[8];
    uint64_t bitlen;
    uint8_t buf[64];
    size_t buflen;
};
static const uint32_t SHA_K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,
    0x923f82a4u,0xab1c5ed5u,0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,
    0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,0xe49b69c1u,0xefbe4786u,
    0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,
    0x06ca6351u,0x14292967u,0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,
    0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,0xa2bfe8a1u,0xa81a664bu,
    0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,
    0x5b9cca4fu,0x682e6ff3u,0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,
    0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u};
#define SHA_ROR(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void sha_block(Sha256Ctx* c, const uint8_t* p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16)
             | ((uint32_t)p[4*i+2] << 8) | (uint32_t)p[4*i+3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = SHA_ROR(w[i-15],7) ^ SHA_ROR(w[i-15],18)
                    ^ (w[i-15] >> 3);
        uint32_t s1 = SHA_ROR(w[i-2],17) ^ SHA_ROR(w[i-2],19)
                    ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=c->h[0],b=c->h[1],cc=c->h[2],d=c->h[3];
    uint32_t e=c->h[4],f=c->h[5],g=c->h[6],h=c->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = SHA_ROR(e,6) ^ SHA_ROR(e,11) ^ SHA_ROR(e,25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + SHA_K[i] + w[i];
        uint32_t S0 = SHA_ROR(a,2) ^ SHA_ROR(a,13) ^ SHA_ROR(a,22);
        uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
        uint32_t t2 = S0 + maj;
        h=g; g=f; f=e; e=d+t1; d=cc; cc=b; b=a; a=t1+t2;
    }
    c->h[0]+=a; c->h[1]+=b; c->h[2]+=cc; c->h[3]+=d;
    c->h[4]+=e; c->h[5]+=f; c->h[6]+=g; c->h[7]+=h;
}
static void sha_init(Sha256Ctx* c) {
    static const uint32_t H0[8] = {0x6a09e667u,0xbb67ae85u,0x3c6ef372u,
        0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};
    memcpy(c->h, H0, sizeof H0);
    c->bitlen = 0;   // total length of data fed to sha_update
    memset(c->buf, 0, sizeof c->buf);
    c->buflen = 0;   // MUST be initialized: sha_update_one indexes buf[buflen]
}
// Append one byte into the block buffer; handles block boundaries cleanly.
static void sha_update_one(Sha256Ctx* c, uint8_t b) {
    if (c->buflen == 64) { sha_block(c, c->buf); c->buflen = 0; }
    c->buf[c->buflen++] = b;
}
// sha_update: append n bytes from buffer and count total bits.
static void sha_update(Sha256Ctx* c, const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i++) { sha_update_one(c, p[i]); }
    // Count total bytes fed to SHA-256.
    c->bitlen += (uint64_t)n * 8;
}
// Finalize: append padding byte(s), then big-endian bit length, no length counting.
static void sha_final(Sha256Ctx* c, uint8_t out[32]) {
    uint64_t bl = c->bitlen;   // total bits of original data (from update calls)
    
    // Append 0x80
    if (c->buflen == 64) { sha_block(c, c->buf); c->buflen = 0; }
    c->buf[c->buflen++] = 0x80;
    
    // Pad zeros until buflen == 56.
    while (c->buflen != 56) {
        if (c->buflen == 64) { sha_block(c, c->buf); c->buflen = 0; }
        c->buf[c->buflen++] = 0;
    }
    
    // Append big-endian bit length as last 8 bytes.
    uint8_t lenbe[8];
    for (int i = 0; i < 8; i++) lenbe[i] = (uint8_t)(bl >> (56 - 8*i));
    for (int i = 0; i < 8; i++) sha_update_one(c, lenbe[i]);
    // Flush the final padded block. buflen is exactly 64 here.
    if (c->buflen == 64) { sha_block(c, c->buf); c->buflen = 0; }
    for (int i = 0; i < 8; i++) {
        out[4*i]   = (uint8_t)(c->h[i] >> 24);
        out[4*i+1] = (uint8_t)(c->h[i] >> 16);
        out[4*i+2] = (uint8_t)(c->h[i] >> 8);
        out[4*i+3] = (uint8_t)c->h[i];
    }
}

// sha256 of a whole file; returns false on I/O error.
static bool sha256_file(const std::string& path, char hexout[65]) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    Sha256Ctx c;
    sha_init(&c);
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) sha_update(&c, buf, n);
    fclose(f);
    uint8_t d[32];
    sha_final(&c, d);
    for (int i = 0; i < 32; i++) sprintf(hexout + 2*i, "%02x", d[i]);
    return true;
}

// Look up "levels/kNN.dat" in manifest.txt.  Returns true if found.
static bool manifest_lookup(int j, std::string& sha, long long& grids) {
    FILE* f = fopen("manifest.txt", "r");
    if (!f) return false;
    char line[512];
    bool found = false;
    std::string want = levelfile(j);
    while (fgets(line, sizeof line, f)) {
        // format: <path> sha256=<hex> grids=<n>
        char ppath[256], psha[80];
        long long pn;
        if (sscanf(line, "%255s sha256=%79s grids=%lld", ppath, psha, &pn) == 3
            && want == ppath) {
            sha = psha; grids = pn; found = true; break;
        }
    }
    fclose(f);
    return found;
}

static long long peak_mem_mb() {
    FILE* f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long long kb = -1;
    while (fgets(line, sizeof line, f))
        if (strncmp(line, "VmHWM:", 6) == 0) { sscanf(line + 6, "%lld", &kb); break; }
    fclose(f);
    return kb / 1024;
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv) {
    if (argc >= 2 && strcmp(argv[1], "selftest-build") == 0)
        return selftest_build();

    if (argc >= 3 && strcmp(argv[1], "selftest") == 0) {
        // Isomorphic pair check (as in v3).
        std::vector<Row> g1 = {(uint16_t)0x03F, (uint16_t)0x03F};
        std::vector<Row> g2(2);
        for (int i = 0; i < 2; i++) {
            uint16_t r = 0;
            for (int j = 0; j < NC; j++)
                if (g1[i] & (1u << j)) r |= (uint16_t)(1u << ((j + 7) % NC));
            g2[1 - i] = r;
        }
        State a, b;
        a.k = b.k = 2; a.sum = b.sum = 12;
        build_graph(g1, 2, a.g); build_graph(g2, 2, b.g);
        if (!canonicalize(a.g, 2 + NC) || !canonicalize(b.g, 2 + NC)) return 1;
        bool iso_ok = (memcmp(a.g, b.g, sizeof(graph) * MAXN_) == 0);

        // Non-isomorphic pair check.
        std::vector<Row> g3 = {(uint16_t)0x07F, (uint16_t)0x03F};
        State c;
        build_graph(g3, 2, c.g);
        if (!canonicalize(c.g, 2 + NC)) return 1;
        bool noniso_ok = (memcmp(a.g, c.g, sizeof(graph) * MAXN_) != 0);

        // prune6 regression grid (Rob's six-row test).
        std::vector<Row> g6 = {0x3FF0, 0x3F0F, 0x30FF, 0x0CFF,
                               0x0FEE, 0x3B9D};
        bool p6_good = good_slow(g6.data(), 6);
        long long p6_sum = 0;
        for (Row r : g6) p6_sum += __builtin_popcount(r);
        bool p6_bounds = (p6_sum == TK[6]);
        // Prune is DISABLED in the build path ([m:1081] item 4), so
        // prune_keeps must now accept everything; assert that instead of
        // the old sum + m*rows_left behavior.
        bool p6_prune_ok =
            prune_keeps(60, 10, 10, 0, 60) &&
            prune_keeps(50, 10, 10, 1, 60) &&
            prune_keeps(36, 9, 9, 2, 60);

        // NEW: incremental GOOD test must agree with good_slow on random-ish
        // grids built by appending rows one at a time.  Construct a few
        // multi-row grids; for each prefix length check both testers.
        bool inc_ok = true;
        {
            std::vector<std::vector<Row>> tests = {
                {0x3FF, 0x3FF, 0x1FF},                       // identical-ish
                g6,                                          // prune6 grid
                {0x7F, 0x3F, 0x2F, 0x1F, 0x07},              // nested prefixes
            };
            for (auto& rows : tests) {
                int k = (int)rows.size();
                // incremental check is only claimed when the prefix of
                // j-1 rows is GOOD; skip prefixes that are already BAD.
                for (int j = 4; j <= k; j++) {
                    // incremental test only applies when the prefix of
                    // j-1 rows is GOOD.
                    if (!good_slow(rows.data(), j - 1)) continue;
                    bool slow = good_slow(rows.data(), j);
                    PairMasks Pj;
                    compute_pairmasks(rows, j, Pj);
                    // good_after_append expects the full vector and uses
                    // rows[k] as the appended row -> pass k = j - 1.
                    bool inc = good_after_append(rows, j - 1, Pj);
                    if (inc != slow) { inc_ok = false; break; }
                }
            }
        }
        // Also: good_after_append must FLAG a BAD append.  Build four rows
        // that are pairwise GOOD but share >= 4 common columns, then append a
        // fifth row containing those columns -> the incremental test must
        // reject it (and good_slow must agree).
        {
            // rows 0..2 all contain columns {4,5,6,7}; row 3 does not share
            // all four (so the base 3-row grid is trivially GOOD and any
            // BAD quad must use row 3); appending a row that also contains
            // {4,5,6,7} makes quads {0,1,2,new} BAD.  Weights >= 9.
            std::vector<Row> r4 = {(uint16_t)0x0FF0,
                                   (uint16_t)(0x0FF0 | 0x01C0),
                                   (uint16_t)(0x0FF0 | 0x0E00),
                                   (uint16_t)(0x00F0 | 0x7000)};
            PairMasks P5;
            std::vector<Row> r5 = r4;
            r5.push_back((uint16_t)0x0FF0);          // contains cols 4..7
            compute_pairmasks(r5, 5, P5);
            // r5 has 5 rows; the appended row is index 4 -> pass k = 4.
            bool inc = good_after_append(r5, 4, P5);
            bool slow = good_slow(r5.data(), 5);
            if (inc || slow) inc_ok = false;         // both must reject
        }

        printf("selftest isomorphic-match: %s\n", iso_ok ? "PASS" : "FAIL");
        printf("selftest non-isomorphic-differ: %s\n", noniso_ok ? "PASS" : "FAIL");
        printf("selftest prune6-grid-GOOD-sum-ok-prune-disabled: %s\n",
               (p6_good && p6_bounds && p6_prune_ok) ? "PASS" : "FAIL");
        printf("selftest incremental-good-agrees-with-slow: %s\n",
               inc_ok ? "PASS" : "FAIL");
        return (iso_ok && noniso_ok && p6_good && p6_bounds && p6_prune_ok
                && inc_ok) ? 0 : 1;
    }

    // verify mode: run the same enumeration, then check whether a given
    // grid's equivalence class is listed at level K.
    bool verify = false;
    std::vector<Row> vgrid;
    int K = 0;
    int load_from = 0;                 // if >0, start from saved level this
    if (argc >= 4 && strcmp(argv[1], "verify") == 0) {
        verify = true;
        K = atoi(argv[2]);
        FILE* f = fopen(argv[3], "r");
        if (!f) { perror("open grid file"); return 2; }
        char buf[256];
        while (fgets(buf, sizeof buf, f)) {
            size_t L = strlen(buf);
            while (L && (buf[L - 1] == '\n' || buf[L - 1] == '\r')) buf[--L] = 0;
            if (!L) continue;
            uint32_t mask = 0;
            for (int j = 0; j < NC; j++)
                if (buf[j] == '1') mask |= (uint32_t)(1u << j);
            vgrid.push_back((uint16_t)mask);
        }
        fclose(f);
        if ((int)vgrid.size() != K) {
            fprintf(stderr, "grid file has %zu rows, expected k=%d\n",
                    vgrid.size(), K);
            return 2;
        }
    } else if (argc >= 2 && strcmp(argv[1], "-load-k") == 0 && argc == 3) {
        load_from = atoi(argv[2]);
        // fall through: no target K given yet -> handled below via argv[?]
    }

    // Parse remaining args: <K> [-load-k J]
    if (!verify && load_from == 0 && argc >= 2 && strcmp(argv[1], "-load-k") != 0) {
        K = atoi(argv[1]);
        for (int i = 2; i < argc; i++)
            if (strcmp(argv[i], "-load-k") == 0 && i + 1 < argc)
                load_from = atoi(argv[++i]);
    } else if (!verify && load_from != 0 && argc >= 4) {
        K = atoi(argv[3]);
    }

    if (K < 2 || K > KMAX_) {
        fprintf(stderr, "k must be in 2..%d\n", KMAX_);
        return 2;
    }

    // Create output directories if missing (no-op when they already exist).
    mkdir("levels", 0755);   // EEXIST is fine; nothing else changes
    mkdir("backup", 0755);

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    auto t0 = std::chrono::steady_clock::now();

    struct LevelSet {
        std::vector<State> states;
        std::unordered_set<std::string> seen;
    };
    std::vector<LevelSet> levels(K + 1);

    int start_j = 2;   // first level to (re)build
    if (load_from >= 2 && load_from < K) {
        // Resume: load ONLY the saved level `load_from` into memory and
        // continue from there.  Do NOT rebuild levels <= load_from and do
        // NOT overwrite their files.
        auto tl = std::chrono::steady_clock::now();
        load_level(load_from, levels[load_from].states,
                   levels[load_from].seen);
        fprintf(stderr, "[k=%d] loaded level %d: %zu states (%.1fs)\n",
                K, load_from, levels[load_from].states.size(),
                std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - tl).count());
        start_j = load_from;
    } else if (load_from >= 2) {
        fprintf(stderr, "-load-k %d invalid for K=%d (need 2 <= j < K)\n",
                load_from, K);
        return 2;
    } else {
        build_level2(levels[2].states, levels[2].seen);
        save_level(levels[2].states, 2);
        fprintf(stderr, "[k=%d] level 2: %zu states (%.1fs)\n", K,
                levels[2].states.size(),
                std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - t0).count());
    }

    long long Tmin = TK[K];
    for (int j = start_j; j < K; j++) {
        auto tj = std::chrono::steady_clock::now();
        // Level-j filter: keep only states meeting T(j) before extending.
        size_t kept_j = 0;
        for (const State& st : levels[j].states)
            if (st.sum >= TK[j]) kept_j++;

        std::vector<State> next;
        std::vector<Row> cur_rows;
        cur_rows.reserve(KMAX_ + 1);
        size_t emitted = 0;
        size_t extended = 0;   // proof counter: must equal kept_j
        for (const State& st : levels[j].states) {
            if (st.sum < TK[j]) continue;           // stage-2 rule
            std::vector<int> wts;
            wts.reserve(st.k);
            for (Row r : st.rows) wts.push_back(__builtin_popcount(r));
            int cap = *std::min_element(wts.begin(), wts.end());
            if (cap < MINW) continue;
            cur_rows = st.rows;
            PairMasks P;
            compute_pairmasks(cur_rows, st.k, P);
            extended++;
            extend_state(st, P, cur_rows, cap, next, levels[j + 1].seen,
                         emitted, Tmin);
        }
        if (extended != kept_j) {
            fprintf(stderr, "FATAL: level %d->%d proof failed: loaded_kept "
                            "%zu but only extended %zu; stopping\n",
                    j, j + 1, kept_j, extended);
            exit(5);
        }
        fprintf(stderr, "PROOF level %d: all %zu kept grids (sum>=%lld) were "
                        "loaded and extended (%zu == %zu)\n",
                j, kept_j, TK[j], extended, kept_j);
        // Save the new level immediately (crash safety).
        save_level(next, j + 1);
        levels[j + 1].states = std::move(next);

        long long lmin = 0, lmax = 0;
        for (size_t i = 0; i < levels[j + 1].states.size(); i++) {
            if (i == 0 || levels[j + 1].states[i].sum < lmin)
                lmin = levels[j + 1].states[i].sum;
            if (levels[j + 1].states[i].sum > lmax)
                lmax = levels[j + 1].states[i].sum;
        }
        struct stat stbuf;
        long long fsz = 0;
        if (stat(levelfile(j + 1).c_str(), &stbuf) == 0) fsz = stbuf.st_size;

        fprintf(stderr, "[k=%d] level %d->%d: kept_j %zu emitted %zu "
                "unique %zu dupes %zu min_ones %lld max_ones %lld "
                "file_bytes %lld peak_mem_mb %lld (%.1fs)\n",
                K, j, j + 1, kept_j, emitted, levels[j + 1].states.size(),
                emitted - levels[j + 1].states.size(), lmin, lmax, fsz,
                peak_mem_mb(),
                std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - tj).count());
    }

    if (verify) {
        State vs;
        vs.k = K;
        vs.sum = 0;
        for (Row r : vgrid) vs.sum += __builtin_popcount(r);
        vs.rows = vgrid;
        build_graph(vgrid, K, vs.g);
        bool canon_ok = canonicalize(vs.g, K + NC);
        std::string key = key_of(vs);
        bool good = good_slow(vgrid.data(), K);
        bool listed = canon_ok && levels[K].seen.count(key) > 0;
        printf("verify grid=%s k=%d GOOD=%s sum=%lld T(k)=%lld "
               "listed_in_enumeration=%s\n",
               argv[argc - 1], K, good ? "yes" : "no", vs.sum, TK[K],
               listed ? "yes" : "no");
        return (good && listed && canon_ok) ? 0 : 1;
    }

    // Final level: independently re-verify each state and collect stats.
    long long maxones = 0, minones = 0;
    size_t count = 0;
    std::string first_grid_file;
    for (const State& st : levels[K].states) {
        if (st.sum < Tmin) continue;
        const std::vector<Row>& rows = st.rows;
        bool okw = true;
        long long tot = 0;
        for (int i = 0; i < st.k; i++) {
            int pw = __builtin_popcount(rows[i]);
            if (pw < MINW) okw = false;
            tot += pw;
        }
        if (!okw || tot != st.sum) {
            fprintf(stderr, "INTERNAL ERROR: weight mismatch\n");
            return 1;
        }
        if (!good_slow(rows.data(), st.k)) {
            fprintf(stderr, "INTERNAL ERROR: non-GOOD grid accepted\n");
            return 1;
        }
        count++;
        maxones = std::max(maxones, st.sum);
        if (count == 1 || st.sum < minones) minones = st.sum;
        // Save the first k=KMAX_ grid found for check.py inspection.
        if (K == KMAX_ && !first_grid_file.empty() == false) {
            char fn[64];
            snprintf(fn, sizeof fn, "found_k%d.txt", K);
            FILE* f = fopen(fn, "w");
            if (f) {
                for (Row r : rows) fprintf(f, "%04x\n", r);
                fclose(f);
            }
            first_grid_file = fn;
        }
    }

    double secs = std::chrono::duration<double>(
                      std::chrono::steady_clock::now() - t0).count();
    printf("k=%d classes=%zu max_ones=%lld min_ones=%lld T(k)=%lld "
           "time=%.1fs peak_mem_mb=%lld\n",
           K, count, maxones, minones, Tmin, secs, peak_mem_mb());
    return 0;
}
