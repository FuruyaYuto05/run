#pragma once
#include "Math.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>
#include <vector>

// 走行距離上に左右の直角コーナーを生成し、表示座標へ変換する。
namespace PrototypeCourse {
inline bool enabled = false;
inline float runDistance = 0.0f;
constexpr float kHalfPi = 1.57079632679f;
constexpr float kTurnApproachOffset = 3.0f;
struct Turn { float distance; float x; float z; float headingBefore; int direction; };
inline std::vector<Turn> turns;
inline size_t activeTurnIndex = 0;
inline float minInterval = 80.0f;
inline float maxInterval = 140.0f;
inline std::mt19937 randomEngine{ std::random_device{}() };

inline void EnsureAhead(float targetDistance) {
	std::uniform_real_distribution<float> interval(minInterval, maxInterval);
	std::bernoulli_distribution direction(0.5);
	while (turns.empty() || turns.back().distance < targetDistance) {
		Turn next{};
		const float spacing = interval(randomEngine);
		if (turns.empty()) {
			next = { spacing, 0.0f, spacing, 0.0f, 1 };
		} else {
			const Turn& previous = turns.back();
			const float heading = std::remainder(previous.headingBefore + previous.direction * kHalfPi, 4.0f * kHalfPi);
			next = { previous.distance + spacing, previous.x + std::sin(heading) * spacing,
				previous.z + std::cos(heading) * spacing, heading, 1 };
		}
		next.direction = direction(randomEngine) ? 1 : -1;
		turns.push_back(next);
	}
}
inline void Initialize(float minimum, float maximum) {
	enabled = false; runDistance = 0.0f; activeTurnIndex = 0;
	minInterval = minimum; maxInterval = maximum; turns.clear();
	randomEngine.seed(std::random_device{}());
	EnsureAhead(300.0f);
}
inline bool Advance(float distance) {
	runDistance = distance;
	EnsureAhead(runDistance + 300.0f);
	bool advanced = false;
	while (activeTurnIndex + 1 < turns.size() && runDistance > turns[activeTurnIndex].distance + 14.0f) {
		++activeTurnIndex; advanced = true;
	}
	return advanced;
}
inline const Turn& CurrentTurn() { return turns[activeTurnIndex]; }
inline const Turn* TurnAt(size_t slot) {
	const size_t index = activeTurnIndex + slot;
	return index < turns.size() ? &turns[index] : nullptr;
}
inline const Turn* PreviousTurnAt(float absoluteZ) {
	auto it = std::lower_bound(turns.begin(), turns.end(), absoluteZ,
		[](const Turn& turn, float z) { return turn.distance < z; });
	return it == turns.begin() ? nullptr : &*std::prev(it);
}
inline Math::Vector3 Center(float absoluteZ) {
	const Turn* previous = PreviousTurnAt(absoluteZ);
	if (!previous) { return { 0.0f, 0.0f, absoluteZ }; }
	const float heading = previous->headingBefore + previous->direction * kHalfPi;
	const float remaining = absoluteZ - previous->distance;
	return { previous->x + std::sin(heading) * remaining, 0.0f,
		previous->z + std::cos(heading) * remaining };
}
inline float ObjectHeading(float z) {
	if (!enabled) { return 0.0f; }
	const Turn* previous = PreviousTurnAt(runDistance + z);
	return previous ? previous->headingBefore + previous->direction * kHalfPi : 0.0f;
}
inline float CameraHeading() {
	const Turn& turn = CurrentTurn();
	const float t = std::clamp((runDistance - turn.distance + 2.0f) / 4.0f, 0.0f, 1.0f);
	return turn.headingBefore + turn.direction * kHalfPi * (t * t * (3.0f - 2.0f * t));
}
inline bool IsNearTurn(float absoluteZ, float clearance) {
	const auto it = std::lower_bound(turns.begin(), turns.end(), absoluteZ - clearance,
		[](const Turn& turn, float z) { return turn.distance < z; });
	return it != turns.end() && std::abs(it->distance - absoluteZ) < clearance;
}
inline bool IsInsideTurn(float absoluteZ, float side, float clearance) {
	auto it = std::lower_bound(turns.begin(), turns.end(), absoluteZ - clearance,
		[](const Turn& turn, float z) { return turn.distance < z; });
	for (; it != turns.end() && it->distance < absoluteZ + clearance; ++it) {
		if (side * it->direction > 0.0f && std::abs(it->distance - absoluteZ) < clearance) { return true; }
	}
	return false;
}
inline Math::Vector3 Map(const Math::Vector3& p) {
	if (!enabled) { return p; }
	const auto center = Center(runDistance + p.z);
	const auto origin = Center(runDistance);
	const float heading = ObjectHeading(p.z);
	return { center.x - origin.x + std::cos(heading) * p.x, p.y,
		center.z - origin.z - std::sin(heading) * p.x };
}
}
