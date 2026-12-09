#include "Player.h"
#include "Object3d.h"
#include "Object3dCommon.h"
#include "Input.h"
#include <algorithm>

#ifdef USE_IMGUI
#include <imgui.h>
#endif

namespace {
constexpr int kLaneCount = 3;
constexpr float kLanePositions[] = { -2.0f, 0.0f, 2.0f };
constexpr int kInvincibleFrames = 120;
constexpr int kBlinkIntervalFrames = 6;
// リザルト演出を確認しやすくするため、いったん開始時HPを1枚にする。
constexpr int kInitialHp = 1;
constexpr float kMaxSpirit = 100.0f;
// 魂を取り続けないと霊力がじわじわ尽きる速度。
constexpr float kSpiritDrainPerSecond = 6.0f;
constexpr float kCollisionSpiritDamage = 35.0f;
// 配置確認用の無敵を解除し、障害物・霊力切れのダメージを有効にする。
constexpr bool kTemporaryNoDamageForLayoutEditing = false;
constexpr float kGroundY = 0.0f;
constexpr float kJumpVelocity = 0.22f;
constexpr float kGravity = 0.012f;
constexpr float kDeltaTime = 1.0f / 60.0f;
}

Player::Player() = default;
Player::~Player() = default;

void Player::Initialize(Object3dCommon* object3dCommon, Input* input) {
	input_ = input;
	laneIndex_ = 1;
	// シーンに入る前から押されていたキーは、新しい入力として扱わない。
	previousLeftPressed_ = input_->Pushkey(DIK_A);
	previousRightPressed_ = input_->Pushkey(DIK_D);
	previousJumpPressed_ = input_->Pushkey(DIK_W);
	previousSlidePressed_ = input_->Pushkey(DIK_S);
	invincibleTimer_ = 0;
	isVisible_ = true;
	hp_ = kInitialHp;
	spirit_ = kMaxSpirit;
	verticalVelocity_ = 0.0f;
	isGrounded_ = true;
	slideTimeRemaining_ = 0.0f;
	object3d_ = std::make_unique<Object3d>();
	object3d_->Initialize(object3dCommon);
	object3d_->SetPrototypePlayer(true);
	// run.glbには忍者のモデルと、アニメーション用の骨が含まれている。
	object3d_->SetModel("Player/run.glb");
	object3d_->SetScale({ 0.46f, 0.46f, 0.46f });
	object3d_->SetTranslate({ 0, 0, 0 });
	// ゲームの進行方向へ正面を向ける。
	object3d_->SetRotate({ 0.0f, 0.0f, 0.0f });
}

void Player::Finalize() {
	object3d_.reset();
	input_ = nullptr;
}

// プレイヤーの更新処理
void Player::Update(float supportHeight) {
	// 無敵状態の処理
	if (invincibleTimer_ > 0) {
		--invincibleTimer_;
		isVisible_ = ((invincibleTimer_ / kBlinkIntervalFrames) % 2) == 0;
	} else {
		isVisible_ = true;
	}

	// 入力処理
	Math::Vector3 position = object3d_->GetTranslate();
	// 左右の入力を取得する。押している間はtrueになる。
	const bool leftPressed = input_->Pushkey(DIK_A);
	const bool rightPressed = input_->Pushkey(DIK_D);
	const bool jumpPressed = input_->Pushkey(DIK_W);
	const bool slidePressed = input_->Pushkey(DIK_S);
	// 押した瞬間だけ反応するようにするため、前回の状態と比較してトリガーを判定する。
	const bool triggerLeft = leftPressed && !previousLeftPressed_;
	const bool triggerRight = rightPressed && !previousRightPressed_;
	const bool triggerJump = jumpPressed && !previousJumpPressed_;
	const bool triggerSlide = slidePressed && !previousSlidePressed_;
	// 前回の状態を更新する。
	previousLeftPressed_ = leftPressed;
	previousRightPressed_ = rightPressed;
	previousJumpPressed_ = jumpPressed;
	previousSlidePressed_ = slidePressed;

	bool acceptInput = true;
#ifdef USE_IMGUI
	acceptInput = !ImGui::GetIO().WantCaptureKeyboard;
#endif
	// 同時押しは移動せず、押した瞬間だけ隣のレーンを選ぶ。
	if (acceptInput && leftPressed != rightPressed) {
		if (triggerLeft) {
			--laneIndex_;
		}
		if (triggerRight) {
			++laneIndex_;
		}
	}
	// レーンの範囲を制限する。
	laneIndex_ = std::clamp(laneIndex_, 0, kLaneCount - 1);

	// 足場から離れた場合はスライディングを終了し、落下状態へ移る。
	if (isGrounded_ && position.y > supportHeight + 0.01f) {
		isGrounded_ = false;
		slideTimeRemaining_ = 0.0f;
	}
	if (slideTimeRemaining_ > 0.0f) {
		slideTimeRemaining_ = (std::max)(0.0f, slideTimeRemaining_ - kDeltaTime);
	}
	// WとSを同時に押した場合はジャンプを優先する。
	if (acceptInput && triggerJump && isGrounded_ && !IsSliding()) {
		verticalVelocity_ = kJumpVelocity;
		isGrounded_ = false;
	} else if (acceptInput && triggerSlide && isGrounded_ && !IsSliding()) {
		slideTimeRemaining_ = slideDuration_;
	}
	if (!isGrounded_) {
		const float previousY = position.y;
		position.y += verticalVelocity_;
		verticalVelocity_ -= kGravity;
		const float landingY = previousY >= supportHeight ? supportHeight : kGroundY;
		if (verticalVelocity_ <= 0.0f && position.y <= landingY) {
			position.y = landingY;
			verticalVelocity_ = 0.0f;
			isGrounded_ = true;
		}
	}

	// 目標まで一定速度で移動する。残り距離が小さければ目標に止める。
	const float targetX = kLanePositions[laneIndex_];
	position.x += std::clamp(targetX - position.x, -moveSpeed_, moveSpeed_);

	object3d_->SetTranslate(position);
	object3d_->Update();
}

void Player::SetSlideDuration(float seconds) {
	if (seconds > 0.0f) { slideDuration_ = seconds; }
}

float Player::GetSlideProgress() const {
	return std::clamp(1.0f - slideTimeRemaining_ / slideDuration_, 0.0f, 1.0f);
}

void Player::UpdateTransformOnly() {
	// 入力や位置は変更せず、現在のカメラを描画行列へ反映する。
	object3d_->Update();
}

void Player::BeginDeathAnimation() {
	// 最後の被弾で非表示になった自機を、死亡アニメーション中は表示する。
	isVisible_ = true;
}

void Player::Draw() {
	if (isVisible_) {
		object3d_->Draw();
	}
}

void Player::OnCollision() {
	if (kTemporaryNoDamageForLayoutEditing) {
		return;
	}
	if (!IsInvincible()) {
		ReduceSpirit(kCollisionSpiritDamage);
		invincibleTimer_ = kInvincibleFrames;
		isVisible_ = false;
	}
}

void Player::UpdateSpirit(float deltaSeconds) {
	if (kTemporaryNoDamageForLayoutEditing) {
		return;
	}
	ReduceSpirit(kSpiritDrainPerSecond * deltaSeconds);
}

void Player::RecoverSpirit(float amount) {
	if (hp_ <= 0 || amount <= 0.0f) {
		return;
	}
	spirit_ = std::clamp(spirit_ + amount, 0.0f, kMaxSpirit);
}

void Player::RecoverHp(int amount) {
	if (hp_ <= 0 || amount <= 0) {
		return;
	}
	hp_ = std::clamp(hp_ + amount, 0, kInitialHp);
}

float Player::GetSpiritRatio() const {
	return std::clamp(spirit_ / kMaxSpirit, 0.0f, 1.0f);
}

void Player::ReduceSpirit(float amount) {
	if (hp_ <= 0 || amount <= 0.0f) {
		return;
	}

	spirit_ = std::clamp(spirit_ - amount, 0.0f, kMaxSpirit);
	if (spirit_ > 0.0f) {
		return;
	}

	--hp_;
	// お札が残っていれば、次の1枚分として霊力を全回復する。
	spirit_ = hp_ > 0 ? kMaxSpirit : 0.0f;
}

// プレイヤーの位置を取得する
const Math::Vector3& Player::GetPosition() const {
	return object3d_->GetTranslate();
}

void Player::DrawImGuiContent() {
#ifdef USE_IMGUI
	Math::Vector3 position = object3d_->GetTranslate();
	ImGui::Text("Position X: %.2f", position.x);
	ImGui::Text("Position Y / Z: %.2f / %.2f (physics controlled)", position.y, position.z);
	ImGui::Combo("Target Lane", &laneIndex_, "Left\0Center\0Right\0");
	ImGui::Text("Target X: %.2f", kLanePositions[laneIndex_]);
	ImGui::Text("Invincible: %s", IsInvincible() ? "true" : "false");
	ImGui::Text("Invincible Timer: %d", invincibleTimer_);
	ImGui::Text("HP: %d", hp_);
	ImGui::Text("Spirit: %.1f / %.1f", spirit_, kMaxSpirit);
	ImGui::Text("Grounded: %s", isGrounded_ ? "true" : "false");
	ImGui::Text("Sliding: %s", IsSliding() ? "true" : "false");

	Math::Vector3 rotation = object3d_->GetRotate();
	if (ImGui::DragFloat3("Rotation", &rotation.x, 0.01f)) {
		object3d_->SetRotate(rotation);
	}

	Math::Vector3 scale = object3d_->GetScale();
	float uniformScale = scale.x;
	if (ImGui::DragFloat("Uniform Scale", &uniformScale, 0.01f, 0.01f, 5.0f)) {
		uniformScale = std::clamp(uniformScale, 0.01f, 5.0f);
		scale = { uniformScale, uniformScale, uniformScale };
		object3d_->SetScale(scale);
	}
	if (ImGui::DragFloat3("Scale", &scale.x, 0.01f)) {
		object3d_->SetScale(scale);
	}

	ImGui::SeparatorText("Player Lighting");
	Object3d::DirectionalLight& light = object3d_->GetDirectionalLight();
	ImGui::ColorEdit4("Light Color", &light.color.x);
	ImGui::DragFloat3("Light Direction", &light.direction.x, 0.01f, -1.0f, 1.0f);
	if (ImGui::DragFloat("Light Intensity", &light.intensity, 0.01f, 0.0f, 5.0f)) {
		light.intensity = std::clamp(light.intensity, 0.0f, 5.0f);
	}
	if (ImGui::DragFloat("Ambient Intensity", &light.ambientIntensity, 0.01f, 0.0f, 1.0f)) {
		light.ambientIntensity = std::clamp(light.ambientIntensity, 0.0f, 1.0f);
	}
	if (ImGui::Button("Reset Player Lighting")) {
		light.color = { 0.48f, 0.60f, 0.82f, 1.0f };
		light.direction = { 0.35f, -1.0f, 0.20f };
		light.intensity = 0.58f;
		light.ambientIntensity = 0.08f;
	}

	if (ImGui::DragFloat("Lane Move Speed", &moveSpeed_, 0.01f, 0.01f, 1.0f)) {
		moveSpeed_ = std::clamp(moveSpeed_, 0.01f, 1.0f);
	}

#endif
}
