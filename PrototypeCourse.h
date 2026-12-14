#pragma once
#include "Math.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>
#include <vector>

// 走行距離上に左右のカーブを生成し、表示座標へ変換する。
namespace PrototypeCourse {
inline bool enabled = false;
inline float runDistance = 0.0f;
constexpr float kHalfPi = 1.57079632679f;
constexpr float kCurveRadius = 16.0f;
constexpr float kCurveLength = kCurveRadius * kHalfPi;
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
			const float direction = static_cast<float>(previous.direction);
			const float x = previous.x + kCurveRadius / direction * (std::cos(previous.headingBefore) - std::cos(heading));
			const float z = previous.z + kCurveRadius / direction * (std::sin(heading) - std::sin(previous.headingBefore));
			const float straight = spacing - kCurveLength;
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
	while (activeTurnIndex + 1 < turns.size() &&
		runDistance >= (std::min)(turns[activeTurnIndex].distance + kCurveLength + 14.0f,
			turns[activeTurnIndex + 1].distance)) {
		++activeTurnIndex; advanced = true;
	}
	return advanced;
}
inline const Turn& CurrentTurn() { return turns[activeTurnIndex]; }
inline const Turn* TurnAt(size_t slot) {
	const size_t index = activeTurnIndex + slot;
	return index < turns.size() ? &turns[index] : nullptr;
}
inline const Turn* GroundTurnAt(size_t slot) {
	const size_t first = activeTurnIndex > 0 ? activeTurnIndex - 1 : 0;
	const size_t index = first + slot;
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
	const float d = static_cast<float>(previous->direction);
	const float elapsed = (std::max)(0.0f, absoluteZ - previous->distance);
	const float angle = previous->headingBefore + d * std::clamp(elapsed / kCurveRadius, 0.0f, kHalfPi);
	const float straight = (std::max)(0.0f, elapsed - kCurveLength);
	return { previous->x + kCurveRadius / d * (std::cos(previous->headingBefore) - std::cos(angle)) + std::sin(angle) * straight,
		0.0f, previous->z + kCurveRadius / d * (std::sin(angle) - std::sin(previous->headingBefore)) + std::cos(angle) * straight };
}
inline float ObjectHeading(float z) {
	if (!enabled) { return 0.0f; }
	const Turn* previous = PreviousTurnAt(runDistance + z);
	if (!previous) { return 0.0f; }
	const float t = std::clamp((runDistance + z - previous->distance) / kCurveRadius, 0.0f, kHalfPi);
	return previous->headingBefore + previous->direction * t;
}
inline float CameraHeading() {
	return ObjectHeading(0.0f);
}
inline bool IsNearTurn(float absoluteZ, float clearance) {
	const auto it = std::lower_bound(turns.begin(), turns.end(), absoluteZ - kCurveLength - clearance,
		[](const Turn& turn, float z) { return turn.distance < z; });
	return it != turns.end() && it->distance <= absoluteZ + clearance;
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
