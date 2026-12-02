#include "CourseSegment.h"
#include "Object3d.h"
#include "Object3dCommon.h"
#include "PrototypeCourse.h"

namespace {
// 森は草地、村は砂紋の床を参道の両側に敷く。
constexpr float kForestGroundHalfWidthScale = 1.875f;
constexpr float kForestGroundSideOffset = 6.25f;
constexpr float kForestGroundYOffset = 0.03f;
// 砂紋モデルは原点より最大0.06高いので、石畳より確実に低く置く。
constexpr float kVillageGroundYOffset = 0.18f;
}

CourseSegment::CourseSegment() = default;
CourseSegment::~CourseSegment() = default;

void CourseSegment::Initialize(Object3dCommon* object3dCommon, const Math::Vector3& initialPosition) {
	object3d_ = std::make_unique<Object3d>();
	object3d_->Initialize(object3dCommon);
	// 参道用の平面モデルを設定する。
	object3d_->SetModel("road.obj");

	// road.objを横幅5、奥行き12程度の道として使用する。
	object3d_->SetScale({ 2.5f, 1.02f, 1.0f });
	object3d_->SetRotate({ -1.5707963f, 0.0f, 0.0f });
	object3d_->SetTranslate(initialPosition);
	for (size_t i = 0; i < forestGround_.size(); ++i) {
		auto& ground = forestGround_[i];
		ground = std::make_unique<Object3d>();
		ground->Initialize(object3dCommon);
		ground->SetModel("building/k_ryu_samon.glb");
		ground->SetScale({ kForestGroundHalfWidthScale, 1.0f, 0.5f });
		auto& light = ground->GetDirectionalLight();
		light.color = { 0.48f, 0.60f, 0.82f, 1.0f };
		light.intensity = 0.58f;
		light.ambientIntensity = 0.08f;
		auto groundPosition = initialPosition;
		groundPosition.x += i == 0 ? -kForestGroundSideOffset : kForestGroundSideOffset;
		groundPosition.y -= kVillageGroundYOffset;
		ground->SetTranslate(groundPosition);
	}
}

void CourseSegment::Finalize() {
	for (auto& ground : forestGround_) { ground.reset(); }
	object3d_.reset();
}

void CourseSegment::Update() {
	object3d_->Update();
	for (const auto& ground : forestGround_) { ground->Update(); }
}

void CourseSegment::Draw() {
	// 円弧では横長の草地を一枚ずつ回すと重なりが蛇腹状に見える。
	// その区間は曲線用の連続した下地を使い、短冊状の草地を描かない。
	bool trialCurveGround = false;
	if (forest_ && PrototypeCourse::enabled && !PrototypeCourse::turns.empty()) {
		const float absoluteZ = PrototypeCourse::runDistance + object3d_->GetTranslate().z;
		const float start = PrototypeCourse::turns.front().distance;
		trialCurveGround = absoluteZ >= start - 8.0f &&
			absoluteZ <= start + PrototypeCourse::kTrialCurveLength + 8.0f;
	}
	if (!trialCurveGround) {
		for (const auto& ground : forestGround_) { ground->Draw(); }
	}
	object3d_->Draw();
}

const Math::Vector3& CourseSegment::GetPosition() const {
	return object3d_->GetTranslate();
}

void CourseSegment::SetPosition(const Math::Vector3& position) {
	object3d_->SetTranslate(position);
	for (size_t i = 0; i < forestGround_.size(); ++i) {
		auto groundPosition = position;
		groundPosition.x += i == 0 ? -kForestGroundSideOffset : kForestGroundSideOffset;
		groundPosition.y -= forest_ ? kForestGroundYOffset : kVillageGroundYOffset;
		forestGround_[i]->SetTranslate(groundPosition);
	}
}

void CourseSegment::SetForest(bool forest) {
	if (forest_ == forest) { return; }
	forest_ = forest;
	const auto position = object3d_->GetTranslate();
	SetPosition(position);
	for (const auto& ground : forestGround_) {
		ground->SetModel(forest ? "building/yn_terrain_hollow.glb" : "building/k_ryu_samon.glb");
		auto& light = ground->GetDirectionalLight();
		light.color = forest ? Math::Vector4{ 0.72f, 0.85f, 0.68f, 1.0f } : Math::Vector4{ 0.48f, 0.60f, 0.82f, 1.0f };
		light.intensity = forest ? 0.70f : 0.58f;
		light.ambientIntensity = forest ? 0.20f : 0.08f;
	}
	if (forest_) {
		object3d_->SetModel("building/yn_trail_plaza.glb");
		object3d_->SetScale({ 1.25f, 1.0f, 0.5f });
		object3d_->SetRotate({ 0.0f, 0.0f, 0.0f });
	} else {
		object3d_->SetModel("road.obj");
		object3d_->SetScale({ 2.5f, 1.02f, 1.0f });
		object3d_->SetRotate({ -1.5707963f, 0.0f, 0.0f });
	}
}
