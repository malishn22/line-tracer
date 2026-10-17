#include "strokes.h"

#include <algorithm>
#include <cmath>

namespace lt {

namespace {
constexpr double PAUSE_MS = 100;  // a time gap longer than this is a rest
constexpr double SMOOTH_MS = 15;  // half-width of the speed smoothing window (samples are ~4 ms, whole pixels)
constexpr double PEAK_MS = 300;   // how far either side to look for the peaks around a valley
constexpr double VALLEY = 0.25;   // a valley splits if speed < VALLEY * the lower of the two peaks

struct Split {
    size_t at;     // local sample index the boundary sits on
    double speed;  // how weak the boundary is: pauses are 0, valleys their speed. Merges cross the fastest one.
};

// Split the unbroken run of samples [a, b) and append its stroke ends to out.
void segmentRun(const Path& p, size_t a, size_t b, std::vector<uint32_t>& out) {
    const size_t n = b - a;
    if (n < 3) {
        out.push_back(uint32_t(b - 1));
        return;
    }
    std::vector<double> T(n), D(n, 0.0), v(n);
    for (size_t i = 0; i < n; ++i) {
        const Sample& s = p.samples[a + i];
        T[i] = s.ms;
        if (i) D[i] = D[i - 1] + std::hypot(double(s.x) - p.samples[a + i - 1].x, double(s.y) - p.samples[a + i - 1].y);
    }
    // speed averaged over +-SMOOTH_MS (at least one neighbour), so pixel and timer jitter don't make valleys
    for (size_t i = 0; i < n; ++i) {
        size_t k = size_t(std::lower_bound(T.begin(), T.end(), T[i] - SMOOTH_MS) - T.begin());
        size_t j = size_t(std::upper_bound(T.begin(), T.end(), T[i] + SMOOTH_MS) - T.begin()) - 1;
        k = std::min(k, i ? i - 1 : 0);
        j = std::max(j, std::min(i + 1, n - 1));
        v[i] = (D[j] - D[k]) / std::max(T[j] - T[k], 1.0);
    }
    // valleys: local minima well below the peaks on both sides; one per valley (the slowest point)
    std::vector<Split> valleys;
    for (size_t i = 1; i + 1 < n; ++i) {
        if (v[i] > v[i - 1] || v[i] > v[i + 1]) continue;
        size_t lk = size_t(std::lower_bound(T.begin(), T.end(), T[i] - PEAK_MS) - T.begin());
        size_t rj = size_t(std::upper_bound(T.begin(), T.end(), T[i] + PEAK_MS) - T.begin());
        double lp = *std::max_element(v.begin() + ptrdiff_t(lk), v.begin() + ptrdiff_t(i) + 1);
        double rp = *std::max_element(v.begin() + ptrdiff_t(i), v.begin() + ptrdiff_t(rj));
        if (v[i] >= VALLEY * std::min(lp, rp)) continue;
        if (!valleys.empty() && T[i] - T[valleys.back().at] <= 2 * SMOOTH_MS) {
            if (v[i] < valleys.back().speed) valleys.back() = Split{i, v[i]};
        } else {
            valleys.push_back(Split{i, v[i]});
        }
    }
    // pauses: the rest ends at sample i-1; they replace any valley found right at them
    std::vector<size_t> pauses;
    for (size_t i = 1; i < n; ++i)
        if (T[i] - T[i - 1] > PAUSE_MS) pauses.push_back(i - 1);
    std::vector<Split> splits;
    size_t pi = 0;
    for (const Split& s : valleys) {
        while (pi < pauses.size() && T[pauses[pi]] < T[s.at] - 2 * SMOOTH_MS) ++pi;
        if (pi < pauses.size() && std::fabs(T[pauses[pi]] - T[s.at]) <= 2 * SMOOTH_MS) continue;
        splits.push_back(s);
    }
    for (size_t at : pauses)
        if (at > 0 && at + 1 < n) splits.push_back(Split{at, 0.0});
    std::sort(splits.begin(), splits.end(), [](const Split& x, const Split& y) { return x.at < y.at; });

    // merge short pieces into the neighbour across the weaker boundary; piece k spans splits[k-1]..splits[k]
    size_t k = 0;
    while (!splits.empty() && k <= splits.size()) {
        size_t st = k ? splits[k - 1].at : 0, en = k < splits.size() ? splits[k].at : n - 1;
        if (D[en] - D[st] >= STROKE_MIN_LEN) {
            ++k;
            continue;
        }
        double left = k ? splits[k - 1].speed : -1, right = k < splits.size() ? splits[k].speed : -1;
        if (left >= right) {
            splits.erase(splits.begin() + ptrdiff_t(k - 1));
            --k;  // the grown left piece may still be short
        } else {
            splits.erase(splits.begin() + ptrdiff_t(k));
        }
    }
    for (const Split& s : splits) out.push_back(uint32_t(a + s.at));
    out.push_back(uint32_t(b - 1));
}
}  // namespace

std::vector<uint32_t> buildStrokes(const Path& p) {
    std::vector<uint32_t> ends;
    const size_t n = p.samples.size();
    if (n == 0) return ends;
    size_t a = 0;
    for (size_t i = 1; i < n; ++i)
        if (!p.isSegment(i)) {
            segmentRun(p, a, i, ends);
            a = i;
        }
    segmentRun(p, a, n, ends);
    return ends;
}

bool validStrokes(const std::vector<uint32_t>& ends, size_t n) {
    if (n == 0) return ends.empty();
    if (ends.empty() || ends.back() != n - 1) return false;
    for (size_t k = 1; k < ends.size(); ++k)
        if (ends[k] <= ends[k - 1]) return false;
    return true;
}

bool strokeOf(const Path& p, size_t i, size_t& lo, size_t& hi) {
    const auto& e = p.strokeEnds;
    if (e.empty() || i == 0 || i > e.back()) return false;
    size_t k = size_t(std::lower_bound(e.begin(), e.end(), uint32_t(i)) - e.begin());
    lo = k ? e[k - 1] + 1 : 1;
    hi = e[k];
    return true;
}

}  // namespace lt
