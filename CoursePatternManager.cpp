#include "CoursePatternManager.h"

#include "Object3dCommon.h"
#include "Object3d.h"
#include "Model.h"
#include "ModelManager.h"
#include "Logger.h"
#include "PrototypeCourse.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kLanePositions[] = { -2.0f, 0.0f, 2.0f };
constexpr int kLaneCount = 3;
constexpr float kLanternY = 0.0f;
constexpr float kLogY = 0.33f;
constexpr float kSoulY = 1.10f;
constexpr float kOfudaY = 1.45f;
constexpr float kKeepAheadDistance = 115.0f;
struct PlatformKind { const char* model; float scale; float height; float length; float halfWidth; float rotation; };
constexpr PlatformKind kForestPlatform{ "building/yn_nature_log.glb", 2.0f, 0.661213f * 2.0f, 2.62f * 2.0f, 0.50f, 1.5707963f };
constexpr PlatformKind kVillagePlatform{ "building/k_hei.glb", 0.45f, 3.532f * 0.45f, 6.69f * 0.45f, 0.50f, 0.0f };
constexpr int kForestPlatformCount = 2;
constexpr int kVillagePlatformCount = 4;
constexpr float kPlatformClearance = 12.0f;
constexpr float kRemoveBehindDistance = 4.0f;
constexpr float kLanternCollisionHalfWidth = 0.8f;
constexpr float kLanternCollisionHalfDepth = 0.8f;
constexpr float kLogCollisionHalfWidth = 3.4f;
constexpr float kLogCollisionHalfDepth = 0.8f;
constexpr float kLogJumpClearHeight = 0.85f;
constexpr float kPlatformTopTolerance = 0.05f;

// コースパターンの種類
float ObstacleY(ObstacleType type) {
	return type == ObstacleType::Log ? kLogY : kLanternY;
}
}

void CoursePatternManager::Initialize(Object3dCommon* object3dCommon) {
	object3dCommon_ = object3dCommon;
	settings_ = GameSettings{};
	std::string settingsError;
	if (!LoadGameSettings(settings_, settingsError)) {
		Logger::Log("[GameSettings] " + settingsError + "; using defaults.\n");
	}
	nextPlatformDistance_ = 35.0f;
	horseWalk_ = LoadAnimationFile("resources/building", "horse_walk.glb", "Walk");
	horseAnimationTime_ = 0.0f;
	nextPatternZ_ = 20.0f;
	while (nextPatternZ_ < kKeepAheadDistance) { AppendPattern(); }
}

void CoursePatternManager::Finalize() {
	platforms_.clear();
	platformCenters_.clear();
	for (const auto& obstacle : obstacles_) {
		obstacle->Finalize();
	}
	for (const auto& item : items_) {
		item->Finalize();
	}
	obstacles_.clear();
	items_.clear();
	object3dCommon_ = nullptr;
}

void CoursePatternManager::Update(float cameraZ, float moveSpeed, float deltaTime) {
	for (const auto& platform : platforms_) {
		auto position = platform.object->GetTranslate();
		position.z -= moveSpeed;
		platform.object->SetTranslate(position);
		platform.object->Update();
	}
	for (const auto& obstacle : obstacles_) {
		Math::Vector3 position = obstacle->GetPosition();
		position.z -= moveSpeed;
		obstacle->SetPosition(position);
		obstacle->Update(moveSpeed);
	}
	for (const auto& item : items_) {
		Math::Vector3 position = item->GetPosition();
		position.z -= moveSpeed;
		item->SetPosition(position);
		item->Update(deltaTime, moveSpeed);
	}
	if (moveSpeed > 0.0f && horseWalk_.duration > 0.0f) {
		horseAnimationTime_ = std::fmod(horseAnimationTime_ + deltaTime, horseWalk_.duration);
		if (auto* horse = ModelManager::GetInstance()->FindModel("building/horse_walk.glb")) {
			horse->UpdateSkeleton(horseWalk_, horseAnimationTime_);
		}
	}

	nextPatternZ_ -= moveSpeed;
	RemovePassedObjects(cameraZ);
	while (nextPatternZ_ < cameraZ + kKeepAheadDistance) {
		AppendPattern();
	}
}

void CoursePatternManager::UpdateTransformOnly() {
	for (const auto& obstacle : obstacles_) { obstacle->UpdateTransformOnly(); }
	for (const auto& item : items_) { item->UpdateTransformOnly(); }
	for (const auto& platform : platforms_) { platform.object->Update(); }
}

void CoursePatternManager::Draw() {
	for (const auto& platform : platforms_) {
		const float z = platform.object->GetTranslate().z;
		if (z > -10.0f && z < kKeepAheadDistance) { platform.object->Draw(); }
	}
	for (const auto& obstacle : obstacles_) {
		obstacle->Draw();
	}
	for (const auto& item : items_) {
		item->Draw();
	}
}

bool CoursePatternManager::CheckCollision(const Math::Vector3& playerPosition, bool isSliding) const {
	// 上面に着地したときは安全。足場より低い位置で横や端に触れた場合だけ衝突する。
	for (const auto& platform : platforms_) {
		const auto& position = platform.object->GetTranslate();
		if (playerPosition.y < platform.height - kPlatformTopTolerance &&
			std::abs(playerPosition.x - position.x) <= platform.halfWidth &&
			std::abs(playerPosition.z - position.z) <= platform.halfLength) {
			return true;
		}
	}
	for (const auto& obstacle : obstacles_) {
		const Math::Vector3& position = obstacle->GetPosition();
		if (!obstacle->IsReadyForCollision()) {
			continue;
		}
		const bool isLog = obstacle->GetType() == ObstacleType::Log;
		const bool isHorse = obstacle->GetType() == ObstacleType::Horse;
		const bool isRope = obstacle->GetType() == ObstacleType::Rope;
		if (isRope && isSliding) { continue; }
		if (isLog && playerPosition.y > kLogJumpClearHeight) {
			continue;
		}
		const float halfWidth = isLog ? kLogCollisionHalfWidth : (isHorse ? 0.4f : kLanternCollisionHalfWidth);
		const float halfDepth = isLog ? kLogCollisionHalfDepth : (isHorse ? 0.3f : (isRope ? 0.5f : kLanternCollisionHalfDepth));
		if (std::abs(playerPosition.x - position.x) <= halfWidth &&
			std::abs(playerPosition.z - position.z) <= halfDepth) {
			return true;
		}
	}
	return false;
}

bool CoursePatternManager::IsHorseEntranceAt(float side, float relativeZ) const {
	for (const auto& obstacle : obstacles_) {
		if (obstacle->GetType() == ObstacleType::Horse && obstacle->GetEntranceSide() == side &&
			std::abs(obstacle->GetPosition().z - relativeZ) < 3.5f) { return true; }
	}
	return false;
}

float CoursePatternManager::GetSupportHeight(const Math::Vector3& playerPosition) const {
	for (const auto& platform : platforms_) {
		const auto& p = platform.object->GetTranslate();
		if (std::abs(playerPosition.x - p.x) <= platform.halfWidth &&
			std::abs(playerPosition.z - p.z) <= platform.halfLength) { return platform.height; }
	}
	return 0.0f;
}

ItemType CoursePatternManager::CheckCollection(const Math::Vector3& playerPosition) {
	constexpr float kCollectionHalfWidth = 0.72f;
	constexpr float kCollectionHalfDepth = 0.82f;
	for (auto it = items_.begin(); it != items_.end(); ++it) {
		const Math::Vector3& position = (*it)->GetPosition();
		if (std::abs(playerPosition.x - position.x) > kCollectionHalfWidth ||
			std::abs(playerPosition.z - position.z) > kCollectionHalfDepth ||
			std::abs(playerPosition.y - position.y) > 1.6f) {
			continue;
		}
		const ItemType type = (*it)->GetType();
		(*it)->Finalize();
		items_.erase(it);
		return type;
	}
	return ItemType::None;
}
// コースパターンを追加す
void CoursePatternManager::AppendPattern() {
	if (PrototypeCourse::runDistance + nextPatternZ_ >= nextPlatformDistance_ &&
		TryAppendPlatform(nextPatternZ_ + kPlatformClearance)) { return; }
	const PatternType pattern = ChoosePattern();
	const float z = nextPatternZ_;
	const SpawnPatternSettings& config = settings_.patterns[static_cast<size_t>(pattern)];

	switch (pattern) {
		// ここにパターンごとの障害物やアイテムの配置を追加する
	case PatternType::SoulPair: {
		// 2個の魂は障害物なしで、どのレーンにも自然に置く。
		const int lane = RandomLaneIndex();
		AddItemRow(ItemType::MiniSoul, lane, z, config);
		break;
	}
	case PatternType::LanternDetour: {
		// 石灯籠はもっとも多い基本障害物。空いたレーンに魂を2個置く。
		const int blockedLane = RandomLaneIndex();
		const int rewardLane = RandomDifferentLane(blockedLane);
		const bool village = PrototypeCourse::runDistance + z + config.obstacleOffset >= settings_.villageStart;
		std::bernoulli_distribution chooseRope(settings_.villageRopeChance);
		AddObstacle(village && chooseRope(randomEngine_) ? ObstacleType::Rope : ObstacleType::StoneLantern,
			kLanePositions[blockedLane], z + config.obstacleOffset);
		AddItemRow(ItemType::MiniSoul, rewardLane, z, config);
		break;
	}
	case PatternType::LogReward: {
		// 低頻度の丸太。飛び越えた先に5個並べて、ジャンプする理由を作る。
		// 丸太は左右どちらかの道の外側で立たせ、近づくと中央へ倒す。
		std::bernoulli_distribution sideDistribution(0.5);
		const float standingSideX = sideDistribution(randomEngine_) ? -settings_.logSideX : settings_.logSideX;
		const bool village = PrototypeCourse::runDistance + z + config.obstacleOffset >= settings_.villageStart;
		AddObstacle(village ? ObstacleType::Horse : ObstacleType::Log, standingSideX, z + config.obstacleOffset);
		AddItemRow(ItemType::MiniSoul, 1, z, config);
		forceSoulPairAfterLog_ = true;
		break;
	}
	case PatternType::OfudaDetour: {
		// 回復お札は障害物の奥、かつ魂の列とは異なるレーンにだけ置く。
		const int blockedLane = RandomLaneIndex();
		const int ofudaLane = RandomDifferentLane(blockedLane);
		AddObstacle(ObstacleType::StoneLantern, kLanePositions[blockedLane], z + config.obstacleOffset);
		AddItemRow(ItemType::HealOhuda, ofudaLane, z, config);
		break;
	}
	}
	nextPatternZ_ += config.advance;
	previousPattern_ = pattern;
}
// コースパターンを追加する際に、障害物の奥にプラットフォームを置く場合がある
bool CoursePatternManager::TryAppendPlatform(float z) {
	const float absolute = PrototypeCourse::runDistance + z;
	const bool forest = absolute < settings_.villageStart;
	const PlatformKind& kind = forest ? kForestPlatform : kVillagePlatform;
	const int count = forest ? kForestPlatformCount : kVillagePlatformCount;
	const float lastCenterZ = z + kind.length * static_cast<float>(count - 1);
	const float end = PrototypeCourse::runDistance + lastCenterZ;
	// 角と鳥居の前後は、レーン変更やジャンプの余裕を確保する。
	if (PrototypeCourse::IsNearTurn(absolute, 24.0f) ||
		PrototypeCourse::IsNearTurn(end, 24.0f) ||
		(absolute < settings_.villageStart + 40.0f && end > settings_.villageStart - 40.0f)) { return false; }
	for (const auto& obstacle : obstacles_) {
		const float obstacleZ = obstacle->GetPosition().z;
		if (obstacleZ >= z - kPlatformClearance && obstacleZ <= lastCenterZ + kPlatformClearance) { return false; }
	}
	for (const auto& item : items_) {
		const float itemZ = item->GetPosition().z;
		if (itemZ >= z - kPlatformClearance && itemZ <= lastCenterZ + kPlatformClearance) { return false; }
	}
	std::bernoulli_distribution chooseRight(0.5);
	const float laneX = kLanePositions[chooseRight(randomEngine_) ? 2 : 0];
	for (int i = 0; i < count; ++i) {
		const float center = z + i * kind.length;
		Platform platform;
		platform.height = kind.height;
		platform.halfLength = kind.length * 0.5f;
		platform.halfWidth = kind.halfWidth;
		platform.object = std::make_unique<Object3d>();
		platform.object->Initialize(object3dCommon_);
		platform.object->SetModel(kind.model);
		platform.object->SetScale({ kind.scale, kind.scale, kind.scale });
		platform.object->SetRotate({ 0.0f, kind.rotation, 0.0f });
		platform.object->SetTranslate({ laneX, 0.0f, center });
		platform.object->Update();
		platforms_.push_back(std::move(platform));
		platformCenters_.push_back(PrototypeCourse::runDistance + center);
		auto soul = std::make_unique<Item>();
		soul->Initialize(object3dCommon_, ItemType::MiniSoul, { laneX, kind.height + kSoulY, center });
		items_.push_back(std::move(soul));
	}
	std::uniform_real_distribution<float> interval(settings_.platformMinInterval, settings_.platformMaxInterval);
	nextPlatformDistance_ = absolute + interval(randomEngine_);
	nextPatternZ_ = lastCenterZ + kPlatformClearance;
	return true;
}
// ランダムにパターンを選ぶ
// ただし、丸太の後は必ず魂の列を置く
void CoursePatternManager::AddObstacle(ObstacleType type, float x, float z) {
	// 曲がり角前後には通常の障害物を置かない。
	const float absoluteDistance = PrototypeCourse::runDistance + z;
	for (float center : platformCenters_) { if (std::abs(absoluteDistance - center) < kPlatformClearance) { return; } }
	if (PrototypeCourse::IsNearTurn(absoluteDistance, 16.0f)) { return; }
	auto obstacle = std::make_unique<Obstacle>();
	obstacle->Initialize(object3dCommon_, { x, ObstacleY(type), z }, type);
	obstacle->Update();
	obstacles_.push_back(std::move(obstacle));
}
// アイテムは障害物の奥に置くことが多いので、障害物の奥に置く場合はzを少し大きめにする。
void CoursePatternManager::AddItem(ItemType type, int laneIndex, float z) {
	for (float center : platformCenters_) { if (std::abs(PrototypeCourse::runDistance + z - center) < kPlatformClearance) { return; } }
	auto item = std::make_unique<Item>();
	item->Initialize(object3dCommon_, type, { kLanePositions[laneIndex], type == ItemType::HealOhuda ? kOfudaY : kSoulY, z });
	items_.push_back(std::move(item));
}

void CoursePatternManager::AddItemRow(ItemType type, int laneIndex, float patternZ, const SpawnPatternSettings& config) {
	for (int i = 0; i < config.itemCount; ++i) {
		AddItem(type, laneIndex, patternZ + config.itemOffset + config.itemSpacing * static_cast<float>(i));
	}
}
// ランダムにレーン番号を返す
CoursePatternManager::PatternType CoursePatternManager::ChoosePattern() {
	if (forceSoulPairAfterLog_) {
		forceSoulPairAfterLog_ = false;
		return PatternType::SoulPair;
	}
	// 灯籠70%、通常の魂10%、回復お札13%、丸太7%。
	// お札のパターンにも灯籠を置くため、全体として灯籠が主役になる。
	// 連続で同じ形が続かないよう再抽選する。
	const std::array<float, 4> weights = { settings_.patterns[0].weight, settings_.patterns[1].weight,
		settings_.patterns[2].weight, settings_.patterns[3].weight };
	std::discrete_distribution<int> distribution(weights.begin(), weights.end());
	PatternType result = previousPattern_;
	for (int attempt = 0; attempt < 4 && result == previousPattern_; ++attempt) {
		result = static_cast<PatternType>(distribution(randomEngine_));
	}
	return result;
}
// ランダムにレーンを選ぶ
int CoursePatternManager::RandomLaneIndex() {
	std::uniform_int_distribution<int> distribution(0, kLaneCount - 1);
	return distribution(randomEngine_);
}
// ランダムにレーンを選ぶが、指定されたレーンとは異なるレーンを返す
int CoursePatternManager::RandomDifferentLane(int excludedLane) {
	std::uniform_int_distribution<int> distribution(0, kLaneCount - 2);
	const int value = distribution(randomEngine_);
	return value >= excludedLane ? value + 1 : value;
}
// すでに通過した障害物やアイテムを削除する
void CoursePatternManager::RemovePassedObjects(float cameraZ) {
	const float border = cameraZ - kRemoveBehindDistance;
	auto removeObstacle = [border](const std::unique_ptr<Obstacle>& obstacle) {
		if (obstacle->GetPosition().z >= border) { return false; }
		obstacle->Finalize();
		return true;
	};
	auto removeItem = [border](const std::unique_ptr<Item>& item) {
		if (item->GetPosition().z >= border) { return false; }
		item->Finalize();
		return true;
	};
	obstacles_.erase(std::remove_if(obstacles_.begin(), obstacles_.end(), removeObstacle), obstacles_.end());
	items_.erase(std::remove_if(items_.begin(), items_.end(), removeItem), items_.end());
	platforms_.erase(std::remove_if(platforms_.begin(), platforms_.end(), [border](const Platform& platform) {
		return platform.object->GetTranslate().z + platform.halfLength < border;
	}), platforms_.end());
	platformCenters_.erase(std::remove_if(platformCenters_.begin(), platformCenters_.end(), [](float center) {
		return center < PrototypeCourse::runDistance - 40.0f;
	}), platformCenters_.end());
}
