#include "CourseManager.h"
#include "CourseSegment.h"
#include "DebugLayout.h"
#include "Object3d.h"
#include "Object3dCommon.h"
#include "PrototypeCourse.h"
#include "GameSettings.h"
#include <algorithm>

#ifdef USE_IMGUI
#include <imgui.h>
#endif
// コースセグメントの数と長さを定義
namespace {
// コースセグメントの数
constexpr int kCourseSegmentCount = 48;
// 追加した3枚はスタート位置より後方へ配置する
constexpr int kRearCourseSegmentCount = 18;
// コースセグメントの長さ
constexpr float kCourseSegmentLength = 2.0f;
// コースセグメントの半分の長さ
constexpr float kCourseSegmentHalfLength = kCourseSegmentLength * 0.5f;
// 最初のコースセグメントのZ座標
constexpr float kFirstCourseSegmentZ = 5.0f;
// 角を中心に両側の草地より広く下地を敷き、左右両方の継ぎ目を覆う。
constexpr float kCornerGrassScale = 6.25f;
constexpr float kCornerGrassHeight = -0.08f;
constexpr float kCornerVillageGroundHeight = -0.18f;
// カーブの内外と両端を覆う、平らな一枚の草地。
constexpr float kTrialCurveGroundScale = 12.0f;
constexpr float kTrialCurveGroundThicknessScale = 0.02f;
constexpr float kDeltaTime = 1.0f / 60.0f;
// 10秒ごとに少しずつ速くし、序盤から緊張感を上げる。
constexpr float kSpeedUpIntervalSeconds = 10.0f;
constexpr float kSpeedUpAmount = 0.05f;
constexpr float kMaxMoveSpeed = 0.5f;
}

CourseManager::CourseManager() = default;
CourseManager::~CourseManager() = default;

void CourseManager::Initialize(Object3dCommon* object3dCommon) {
	GameSettings settings;
	std::string settingsError;
	if (LoadGameSettings(settings, settingsError)) { villageStartDistance_ = settings.villageStart; }
	courseSegments_.reserve(kCourseSegmentCount);
	for (int i = 0; i < kCourseSegmentCount; ++i) {
		const float z = kFirstCourseSegmentZ +
			kCourseSegmentLength * (i - kRearCourseSegmentCount);
		auto courseSegment = std::make_unique<CourseSegment>();
		courseSegment->Initialize(object3dCommon, { 0.0f, 0.0f, z });
		courseSegment->SetForest(z < villageStartDistance_);
		courseSegments_.push_back(std::move(courseSegment));
	}
	// 手前・現在・奥の曲がり角に使い回す床を用意する。
	for (size_t i = 0; i < 3; ++i) {
		auto floor = std::make_unique<Object3d>();
		floor->Initialize(object3dCommon);
		floor->SetModel("road.obj");
		floor->SetScale({ 2.5f, 2.5f, 1.0f });
		floor->SetRotate({ -1.5707963f, 0.0f, 0.0f });
		floor->SetTranslate({ 0.0f, -0.005f, PrototypeCourse::TurnAt(i)->distance });
		floor->Update();
		cornerFloors_.push_back(std::move(floor));
		auto ground = std::make_unique<Object3d>();
		ground->Initialize(object3dCommon);
		ground->SetModel("building/yn_terrain_hollow.glb");
		ground->SetPrototypeCourseMapping(false);
		ground->SetScale({ kCornerGrassScale, 1.0f, kCornerGrassScale });
		auto& light = ground->GetDirectionalLight();
		light.color = { 0.72f, 0.85f, 0.68f, 1.0f };
		light.intensity = 0.70f;
		light.ambientIntensity = 0.20f;
		cornerForestGrounds_.push_back(std::move(ground));
	}
	comparisonElapsedTime_ = 0.0f;
	runDistance_ = 0.0f;
	moveSpeed_ = initialMoveSpeed_;
	totalRecycleCount_ = 0;
}

void CourseManager::Finalize() {
	cornerForestGrounds_.clear();
	cornerFloors_.clear();
	for (const auto& courseSegment : courseSegments_) {
		courseSegment->Finalize();
	}
	courseSegments_.clear();
}

void CourseManager::Update(float cameraZ, bool recycleSegments) {
	// コースセグメントが存在しない場合は何もしない
	if (courseSegments_.empty()) {
		return;
	}
	// コースセグメントを更新
	for (const auto& courseSegment : courseSegments_) {
		Math::Vector3 position = courseSegment->GetPosition();
		position.z -= moveSpeed_;
		courseSegment->SetPosition(position);
	}
	if (recycleSegments) {
		comparisonElapsedTime_ += kDeltaTime;
		const int speedLevel = static_cast<int>(comparisonElapsedTime_ / kSpeedUpIntervalSeconds);
		moveSpeed_ = (std::min)(initialMoveSpeed_ + speedLevel * kSpeedUpAmount, kMaxMoveSpeed);
		// スクロールした床の距離を、プレイ距離として記録する。
		runDistance_ += moveSpeed_;
		// 最も奥にある床の位置を基準に、通過した床を前方へ再配置する。
		float furthestZ = courseSegments_.front()->GetPosition().z;
		for (const auto& courseSegment : courseSegments_) {
			furthestZ = (std::max)(furthestZ, courseSegment->GetPosition().z);
		}
		for (const auto& courseSegment : courseSegments_) {
			Math::Vector3 position = courseSegment->GetPosition();
			if (position.z + kCourseSegmentHalfLength < cameraZ) {
				furthestZ += kCourseSegmentLength;
				position.z = furthestZ;
				courseSegment->SetPosition(position);
				++totalRecycleCount_;
			}
		}
	}
	for (const auto& courseSegment : courseSegments_) {
		courseSegment->SetForest(runDistance_ + courseSegment->GetPosition().z < villageStartDistance_);
		courseSegment->Update();
	}
	if (PrototypeCourse::enabled) {
		for (size_t i = 0; i < cornerFloors_.size(); ++i) {
			const auto* turn = PrototypeCourse::TurnAt(i);
			if (!turn) { continue; }
			const bool forest = turn->distance < villageStartDistance_;
			cornerFloors_[i]->SetModel(forest ? "building/yn_trail_plaza.glb" : "road.obj");
			cornerFloors_[i]->SetScale(forest ? Math::Vector3{ 1.25f, 1.0f, 1.25f } : Math::Vector3{ 2.5f, 2.5f, 1.0f });
			cornerFloors_[i]->SetRotate(forest ? Math::Vector3{ 0.0f, 0.0f, 0.0f } : Math::Vector3{ -1.5707963f, 0.0f, 0.0f });
			cornerFloors_[i]->SetTranslate({ 0.0f, -0.005f, turn->distance - PrototypeCourse::runDistance });
			cornerFloors_[i]->Update();
			{
				const auto origin = PrototypeCourse::Center(PrototypeCourse::runDistance);
				auto& ground = cornerForestGrounds_[i];
				const bool trialCurve = forest && PrototypeCourse::IsTrialTurn(*turn);
				ground->SetModel(forest ? "building/yn_terrain_hollow.glb" : "building/k_ryu_samon.glb");
				auto& light = ground->GetDirectionalLight();
				light.color = forest ? Math::Vector4{ 0.72f, 0.85f, 0.68f, 1.0f } : Math::Vector4{ 0.48f, 0.60f, 0.82f, 1.0f };
				light.intensity = forest ? 0.70f : 0.58f;
				light.ambientIntensity = forest ? 0.20f : 0.08f;
				const auto center = trialCurve
					? PrototypeCourse::Center(turn->distance + PrototypeCourse::kTrialCurveLength * 0.5f)
					: Math::Vector3{ turn->x, 0.0f, turn->z };
				ground->SetScale(trialCurve
					? Math::Vector3{ kTrialCurveGroundScale, kTrialCurveGroundThicknessScale, kTrialCurveGroundScale }
					: Math::Vector3{ kCornerGrassScale, 1.0f, kCornerGrassScale });
				ground->SetTranslate({ center.x - origin.x, forest ? kCornerGrassHeight : kCornerVillageGroundHeight, center.z - origin.z });
				ground->SetRotate({ 0.0f, turn->headingBefore, 0.0f });
				ground->Update();
			}
		}
	}
}

void CourseManager::UpdateTransformOnly() {
	// 床を移動させず、現在のカメラを各セグメントの描画行列へ反映する。
	for (const auto& courseSegment : courseSegments_) {
		courseSegment->Update();
	}
	if (PrototypeCourse::enabled) {
		for (const auto& floor : cornerFloors_) { floor->Update(); }
		for (const auto& ground : cornerForestGrounds_) { ground->Update(); }
	}
}

void CourseManager::Draw() {
	if (PrototypeCourse::enabled) {
		for (size_t i = 0; i < cornerFloors_.size(); ++i) {
			const auto* turn = PrototypeCourse::TurnAt(i);
			if (turn && std::abs(turn->distance - PrototypeCourse::runDistance) < 65.0f) {
				cornerForestGrounds_[i]->Draw();
				if (!PrototypeCourse::IsTrialTurn(*turn)) { cornerFloors_[i]->Draw(); }
			}
		}
	}
	// コースセグメントを描画
	for (const auto& courseSegment : courseSegments_) {
		courseSegment->Draw();
	}
}

void CourseManager::DrawImGui() {
#ifdef USE_IMGUI
	DebugLayout::BeginPanel("Course / Performance", DebugLayout::Panel::Left);
	ImGui::DragFloat("Initial Move Speed", &initialMoveSpeed_, 0.01f, 0.0f, kMaxMoveSpeed);
	if (initialMoveSpeed_ < 0.0f) {
		initialMoveSpeed_ = 0.0f;
	}

	const ImGuiIO& io = ImGui::GetIO();
	const float frameTimeMs = io.Framerate > 0.0f ? 1000.0f / io.Framerate : 0.0f;

	ImGui::Separator();
	ImGui::TextColored(
		{ 0.25f, 1.0f, 0.45f, 1.0f },
		"Mode: Floor Reuse");
	ImGui::Text("Elapsed Time: %.1f sec", comparisonElapsedTime_);
	ImGui::Text("Run Distance: %.0f", runDistance_);
	if (PrototypeCourse::enabled) {
		const auto& turn = PrototypeCourse::CurrentTurn();
		ImGui::Text("Next turn: %s in %.1f m", turn.direction > 0 ? "Right" : "Left",
			(std::max)(0.0f, turn.distance - runDistance_));
		ImGui::Text("Turn spacing: %.0f - %.0f m (gameSettings.json)", PrototypeCourse::minInterval, PrototypeCourse::maxInterval);
	}
	ImGui::Text("Current Speed: %.2f", moveSpeed_);
	ImGui::Text("Initial Segments: %d", kCourseSegmentCount);
	ImGui::Text("Current Segments: %zu", courseSegments_.size());
	ImGui::Text("Newly Generated: 0");
	ImGui::Text("Reuse Count: %zu", totalRecycleCount_);
	ImGui::Text("Drawn Floor Objects: %zu", courseSegments_.size());
	ImGui::Text("FPS: %.1f", io.Framerate);
	ImGui::Text("Frame Time: %.3f ms", frameTimeMs);
	ImGui::End();
#endif
}
