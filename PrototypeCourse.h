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
// 最初の曲がり角だけ円弧にする試作。2回目以降は既存の直角コース。
constexpr float kTrialRadius = 16.0f;
constexpr float kTrialCurveLength = kTrialRadius * kHalfPi;
constexpr float kTurnApproachOffset = 3.0f;
struct Turn { float distance; float x; float z; float headingBefore; int direction; };
inline std::vector<Turn> turns;
inline size_t activeTurnIndex = 0;
inline float minInterval = 80.0f;
inline float maxInterval = 140.0f;
inline std::mt19937 randomEngine{ std::random_device{}() };
inline bool IsTrialTurn(const Turn& turn) {
	return !turns.empty() && turn.distance == turns.front().distance;
}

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
			float x = previous.x;
			float z = previous.z;
			float straight = spacing;
			if (IsTrialTurn(previous)) {
				const float direction = static_cast<float>(previous.direction);
				x += kTrialRadius / direction * (std::cos(previous.headingBefore) - std::cos(heading));
				z += kTrialRadius / direction * (std::sin(heading) - std::sin(previous.headingBefore));
				straight -= kTrialCurveLength;
			}
			next = { previous.distance + spacing, x + std::sin(heading) * straight,
				z + std::cos(heading) * straight, heading, 1 };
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
	while (activeTurnIndex + 1 < turns.size() && runDistance > turns[activeTurnIndex].distance +
		(IsTrialTurn(turns[activeTurnIndex]) ? kTrialCurveLength : 0.0f) + 14.0f) {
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
	if (IsTrialTurn(*previous)) {
		const float d = static_cast<float>(previous->direction);
		const float elapsed = (std::max)(0.0f, absoluteZ - previous->distance);
		const float angle = previous->headingBefore + d * std::clamp(elapsed / kTrialRadius, 0.0f, kHalfPi);
		const float straight = (std::max)(0.0f, elapsed - kTrialCurveLength);
		return { previous->x + kTrialRadius / d * (std::cos(previous->headingBefore) - std::cos(angle)) + std::sin(angle) * straight,
			0.0f, previous->z + kTrialRadius / d * (std::sin(angle) - std::sin(previous->headingBefore)) + std::cos(angle) * straight };
	}
	const float heading = previous->headingBefore + previous->direction * kHalfPi;
	const float remaining = absoluteZ - previous->distance;
	return { previous->x + std::sin(heading) * remaining, 0.0f,
		previous->z + std::cos(heading) * remaining };
}
inline float ObjectHeading(float z) {
	if (!enabled) { return 0.0f; }
	const Turn* previous = PreviousTurnAt(runDistance + z);
	if (previous && IsTrialTurn(*previous)) {
		const float t = std::clamp((runDistance + z - previous->distance) / kTrialRadius, 0.0f, kHalfPi);
		return previous->headingBefore + previous->direction * t;
	}
	return previous ? previous->headingBefore + previous->direction * kHalfPi : 0.0f;
}
inline float CameraHeading() {
	const Turn& turn = CurrentTurn();
	if (IsTrialTurn(turn)) {
		return turn.headingBefore + turn.direction * std::clamp((runDistance - turn.distance) / kTrialRadius, 0.0f, kHalfPi);
	}
	const float t = std::clamp((runDistance - turn.distance + 2.0f) / 4.0f, 0.0f, 1.0f);
	return turn.headingBefore + turn.direction * kHalfPi * (t * t * (3.0f - 2.0f * t));
}
inline bool IsNearTurn(float absoluteZ, float clearance) {
	if (!turns.empty() && absoluteZ >= turns.front().distance - clearance &&
		absoluteZ <= turns.front().distance + kTrialCurveLength + clearance) { return true; }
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
