#pragma once

#include "Item.h"
#include "Math.h"
#include "Obstacle.h"
#include "GameSettings.h"
#include <memory>
#include <random>
#include <vector>

class Object3dCommon;
class Object3d;

// 障害物と取得物を別々に抽選せず、遊び方のある一組の配置として管理する。
class CoursePatternManager {
public:
	void Initialize(Object3dCommon* object3dCommon);
	void Finalize();
	void Update(float cameraZ, float moveSpeed, float deltaTime);
	void UpdateTransformOnly();
	void Draw();
	bool CheckCollision(const Math::Vector3& playerPosition) const;
	ItemType CheckCollection(const Math::Vector3& playerPosition);
	float GetSupportHeight(const Math::Vector3& playerPosition) const;

private:
	enum class PatternType {
		SoulPair,
		LanternDetour,
		LogReward,
		OfudaDetour,
	};

	void AppendPattern();
	bool TryAppendPlatform(float z);
	void AddObstacle(ObstacleType type, float x, float z);
	void AddItem(ItemType type, int laneIndex, float z);
	void AddItemRow(ItemType type, int laneIndex, float patternZ, const SpawnPatternSettings& config);
	PatternType ChoosePattern();
	int RandomLaneIndex();
	int RandomDifferentLane(int excludedLane);
	void RemovePassedObjects(float cameraZ);

	Object3dCommon* object3dCommon_ = nullptr;
	std::vector<std::unique_ptr<Obstacle>> obstacles_;
	// 曲がり角からの距離を保持し、各列を失敗判定の地点へ追従させる。
	struct TurnIndicator {
		std::unique_ptr<Obstacle> object;
		float offset = 0.0f;
		size_t turnSlot = 0;
		int blockedLaneSlot = 0;
	};
	std::vector<TurnIndicator> turnIndicators_;
	std::vector<std::unique_ptr<Item>> items_;
	struct Platform {
		std::unique_ptr<Object3d> object;
		float height = 0.0f;
		float halfLength = 0.0f;
		float halfWidth = 0.0f;
	};
	std::vector<Platform> platforms_;
	std::vector<float> platformCenters_;
	std::mt19937 randomEngine_{ std::random_device{}() };
	float nextPatternZ_ = 20.0f;
	float nextPlatformDistance_ = 35.0f;
	PatternType previousPattern_ = PatternType::SoulPair;
	bool forceSoulPairAfterLog_ = false;
	GameSettings settings_{};
};
