#pragma once
// Game rules: which spots a game uses, how far a guess was, what it scores.

#include <cstdint>
#include <string>
#include <vector>

namespace lol {

constexpr int kRounds = 5;
constexpr int kMaxScore = 5000;

// Great-circle distance in metres.
double distanceM(double lat1, double lon1, double lat2, double lon2);

// 0..5000. `diagonalM` is the size of the map played, so a small country is as
// demanding as a big one.
int scoreFor(double distanceM, double diagonalM);

// `rounds` different spot indexes out of `spots`. The same seed always gives
// the same game, on every platform.
std::vector<int> pickSpots(uint64_t seed, int spots, int rounds = kRounds);

// A seed from text (the daily game uses region + version + date).
uint64_t seedFrom(const std::string &text);

} // namespace lol
