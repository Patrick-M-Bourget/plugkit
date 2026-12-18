#pragma once

// New in plugkit, for the drum-bleed validation harness: how predictions and labelled onsets are matched.
// Predictions and annotations are matched one-to-one within a tolerance, nearest first with deterministic ties; a
// prediction unmatched is a false positive, an annotation unmatched a false negative. The matching policy separates
// onset detection (timing only) from target recognition (timing + intended source) and the optional articulation
// classification (timing + source + articulation). Ghost recall is computed from the ground-truth annotations —
// a matched annotation whose ground truth says it is a ghost counts, whatever the prediction's own ghost flag.
// Precision, recall and ghost recall are reported, along with the decision-sample difference from the annotated
// onset. Plain C++, no JUCE.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace plugkit::test::bleed
{

// One event: a sample in the fixture, a label (snare, hat, kick, ghost) and whether it's a ghost (a hit that should
// read as unmatched, e.g. a non-target hit). `confidence` is carried so a caller can decide; the match itself is on
// sample and label only.
struct Event
{
    int sample = 0;
    std::string label;
    bool ghost = false;   // ground truth for annotations; carried for predictions, never gated on by the matcher
    std::string articulation;  // optional, e.g. "soft", "hard", "flam"; empty means unclassified

    bool operator== (const Event&) const = default;
};

// The three matching policies: P9 onset detection (timing only), P11 target detection (timing + intended source)
// and the optional articulation classification (timing + source + articulation). Ghost recall never depends on a
// prediction's own ghost flag; it counts matched ground-truth ghost annotations.
enum class MatchPolicy
{
    OnsetOnly,        // timing only: |sample - annotation.sample| <= tolerance
    Target,           // timing + the intended source: label must agree
    Articulation      // timing + source + articulation: both must agree
};

// One matched pair: a prediction and the annotation it was matched to.
struct MatchedPair
{
    int predictionIndex = -1;
    int annotationIndex = -1;
    int deltaSamples = 0; // prediction - annotation
};

// The result of matching predictions against annotations.
struct MatchReport
{
    int predictions = 0;
    int annotations = 0;
    int truePositives = 0;
    int falsePositives = 0;
    int falseNegatives = 0;

    int ghostAnnotations = 0;
    int ghostTruePositives = 0;

    // Absolute decision-sample deltas of the matched pairs.
    std::vector<int> deltasSamples;

    double precision() const { return truePositives + falsePositives == 0 ? 1.0 : double (truePositives) / (truePositives + falsePositives); }
    double recall() const { return truePositives + falseNegatives == 0 ? 1.0 : double (truePositives) / (truePositives + falseNegatives); }
    double ghostRecall() const { return ghostAnnotations == 0 ? 1.0 : double (ghostTruePositives) / ghostAnnotations; }

    double meanDeltaSamples() const
    {
        if (deltasSamples.empty())
            return 0.0;
        return std::accumulate (deltasSamples.begin(), deltasSamples.end(), 0.0) / deltasSamples.size();
    }

    // The absolute decision-sample error in the 95th percentile (nearest-rank).
    double p95DeltaSamples() const
    {
        if (deltasSamples.empty())
            return 0.0;
        auto absolute = deltasSamples;
        for (auto& d : absolute)
            d = std::abs (d);
        std::sort (absolute.begin(), absolute.end());
        const int index = std::max (0, static_cast<int> (std::ceil (0.95 * absolute.size())) - 1);
        return static_cast<double> (absolute[static_cast<std::size_t> (index)]);
    }
};

// Does a prediction match a ground-truth annotation under the given policy?
inline bool matchesUnderPolicy (const Event& prediction, const Event& annotation, MatchPolicy policy)
{
    if (policy == MatchPolicy::OnsetOnly)
        return true; // onset detection: timing only
    if (prediction.label != annotation.label)
        return false; // target detection and articulation classification: the intended source must agree
    if (policy == MatchPolicy::Articulation)
        return prediction.articulation == annotation.articulation;
    return true; // MatchPolicy::Target
}

// Match predictions to annotations one-to-one within ±toleranceSamples, nearest first with deterministic ties.
// For each prediction (in ascending absolute-lag order, ties broken by prediction sample then annotation sample),
// the nearest unmatched annotation within the window is taken; ties between predictions are broken by sample.
// The policy gates the candidate set before the nearest-first ordering; the ghost flag is never consulted.
inline MatchReport matchEvents (const std::vector<Event>& predictions,
                                const std::vector<Event>& annotations,
                                int toleranceSamples,
                                MatchPolicy policy = MatchPolicy::Target)
{
    struct Candidate
    {
        int predictionIndex;
        int annotationIndex;
        int absoluteLag;
    };

    MatchReport report;
    report.predictions = static_cast<int> (predictions.size());
    report.annotations = static_cast<int> (annotations.size());

    std::vector<Candidate> candidates;
    for (int i = 0; i < report.predictions; ++i)
        for (int j = 0; j < report.annotations; ++j)
        {
            if (! matchesUnderPolicy (predictions[i], annotations[j], policy))
                continue;
            const int lag = predictions[i].sample - annotations[j].sample;
            if (std::abs (lag) > toleranceSamples)
                continue;
            candidates.push_back ({ i, j, std::abs (lag) });
        }

    // Nearest first; ties broken deterministically by prediction then annotation sample.
    std::sort (candidates.begin(), candidates.end(), [] (const Candidate& a, const Candidate& b)
    {
        if (a.absoluteLag != b.absoluteLag) return a.absoluteLag < b.absoluteLag;
        if (a.predictionIndex != b.predictionIndex) return a.predictionIndex < b.predictionIndex;
        return a.annotationIndex < b.annotationIndex;
    });

    std::vector<bool> usedPrediction (report.predictions, false);
    std::vector<bool> usedAnnotation (report.annotations, false);
    std::vector<MatchedPair> pairs;
    for (const auto& candidate : candidates)
    {
        if (usedPrediction[static_cast<std::size_t> (candidate.predictionIndex)] || usedAnnotation[static_cast<std::size_t> (candidate.annotationIndex)])
            continue;
        usedPrediction[static_cast<std::size_t> (candidate.predictionIndex)] = true;
        usedAnnotation[static_cast<std::size_t> (candidate.annotationIndex)] = true;
        const int lag = predictions[static_cast<std::size_t> (candidate.predictionIndex)].sample - annotations[static_cast<std::size_t> (candidate.annotationIndex)].sample;
        pairs.push_back ({ candidate.predictionIndex, candidate.annotationIndex, lag });
    }

    for (const auto& pair : pairs)
    {
        report.truePositives += 1;
        report.deltasSamples.push_back (pair.deltaSamples);
        if (annotations[static_cast<std::size_t> (pair.annotationIndex)].ghost)
            report.ghostTruePositives += 1;
    }
    for (int j = 0; j < report.annotations; ++j)
    {
        if (annotations[static_cast<std::size_t> (j)].ghost)
            report.ghostAnnotations += 1;
        if (! usedAnnotation[static_cast<std::size_t> (j)])
            report.falseNegatives += 1;
    }
    for (int i = 0; i < report.predictions; ++i)
        if (! usedPrediction[static_cast<std::size_t> (i)])
            report.falsePositives += 1;
    return report;
}

// The tolerance of the harness: the ±10 ms matching window the validation plan specifies, at a nominal 48 kHz.
// The tests convert their tolerance in milliseconds at whatever rate the fixture uses.
inline constexpr int nominalTauMs = 10;

// How many samples are in `milliseconds` at `sampleRate`.
inline int samplesOf (double milliseconds, double sampleRate)
{
    return static_cast<int> (std::round (milliseconds * sampleRate / 1000.0));
}

} // namespace plugkit::test::bleed
