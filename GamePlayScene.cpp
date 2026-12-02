#include "GamePlayScene.h"
#include "Camera.h"
#include "Object3d.h"
#include "Object3dCommon.h"
#include "DirectXCommon.h"
#include "WinApp.h"
#include "Model.h"
#include "ModelManager.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "Player.h"
#include "CourseManager.h"
#include "CoursePatternManager.h"
#include "ForestManager.h"
#include "ParticleManager.h"
#include "DebugLayout.h"
#include "PrototypeCourse.h"
#include "GameSettings.h"
#include "AchievementManager.h"
#include "GameOverScene.h"
#include "TitleScene.h"
#include "SceneManager.h"
#include "Input.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <random>

#ifdef USE_IMGUI
#include <imgui.h>
#endif

namespace {
constexpr float kDeltaTime = 1.0f / 60.0f;
constexpr float kOpeningHoldDuration = 0.85f;
constexpr float kOpeningMoveDuration = 2.80f;
constexpr float kPi = 3.1415927f;
constexpr Math::Vector3 kOpeningCameraPosition = { 0.0f, 2.4f, 5.5f };
constexpr Math::Vector3 kOpeningCameraRotation = { 0.266f, kPi, 0.0f };
constexpr Math::Vector3 kOpeningControlPoint1 = { 4.0f, 2.7f, 3.0f };
constexpr Math::Vector3 kOpeningControlPoint2 = { 5.0f, 3.8f, -5.5f };
constexpr Math::Vector3 kGameplayCameraPosition = { 0.0f, 4.0f, -10.0f };
constexpr Math::Vector3 kGameplayCameraRotation = { 0.3f, 0.0f, 0.0f };
constexpr Math::Vector3 kGameplayCameraRotationForOpening = { 0.3f, kPi * 2.0f, 0.0f };
constexpr Math::Vector3 kGhostOpeningPosition = { 0.0f, 0.25f, -4.25f };
constexpr Math::Vector3 kGhostHiddenPosition = { 0.0f, 0.25f, -13.0f };
constexpr Math::Vector3 kGhostScale = { 0.70f, 0.70f, 0.70f };

struct StartRunLayout {
	Math::Vector2 position;
	Math::Vector2 size;
	float rotation;
};

// 自機が映る画面中央を避け、周囲を囲むように配置する。
constexpr std::array<StartRunLayout, 10> kStartRunLayouts = {{
	{{ 170.0f, 95.0f }, { 245.0f, 46.0f }, -0.08f},
	{{1080.0f, 105.0f }, { 225.0f, 42.0f },  0.06f},
	{{ 165.0f, 225.0f }, { 215.0f, 40.0f },  0.04f},
	{{1110.0f, 240.0f }, { 250.0f, 47.0f }, -0.07f},
	{{ 145.0f, 365.0f }, { 235.0f, 44.0f }, -0.03f},
	{{1135.0f, 390.0f }, { 220.0f, 41.0f },  0.08f},
	{{ 185.0f, 515.0f }, { 260.0f, 49.0f },  0.07f},
	{{1090.0f, 535.0f }, { 245.0f, 46.0f }, -0.05f},
	{{ 355.0f, 655.0f }, { 230.0f, 43.0f }, -0.06f},
	{{ 920.0f, 650.0f }, { 270.0f, 51.0f },  0.05f},
}};

constexpr float kStartRunFirstAppearTime = 0.65f;
constexpr float kStartRunAppearInterval = 0.25f;
constexpr float kStartRunPopDuration = 0.12f;
constexpr float kStartRunFadeDuration = 0.60f;
constexpr float kStartRunSizeScale = 1.65f;
constexpr float kDeathImpactDuration = 0.28f;
constexpr float kDeathHoldDuration = 0.45f;
constexpr float kDeathHandCoverDuration = 0.85f;
constexpr float kDeathFadeDuration = 0.65f;
constexpr float kTutorialHoldDuration = 2.5f;
constexpr float kTutorialFadeDuration = 0.5f;
constexpr float kSpiritGaugeFillWidth = 340.0f;
constexpr int kDeathHandColumns = 6;
constexpr int kDeathHandRows = 4;
constexpr int kDeathHandCount = kDeathHandColumns * kDeathHandRows;

using Math::SmoothStep;

// 単色の画面効果は、白い画像を色・位置・大きさで使い分ける。
std::unique_ptr<Sprite> CreateColorOverlay(const Math::Vector2& position, const Math::Vector2& size, const Math::Vector4& color) {
	auto sprite = std::make_unique<Sprite>();
	sprite->Initialize(SpriteCommon::GetInstance(), "resources/human/white.png");
	sprite->SetPosition(position);
	sprite->SetSize(size);
	sprite->SetColor(color);
	return sprite;
}

Math::Vector3 LerpVector3(const Math::Vector3& start, const Math::Vector3& end, float t) {
	return {
		start.x + (end.x - start.x) * t,
		start.y + (end.y - start.y) * t,
		start.z + (end.z - start.z) * t,
	};
}

Math::Vector3 CubicBezierVector3(
	const Math::Vector3& start,
	const Math::Vector3& control1,
	const Math::Vector3& control2,
	const Math::Vector3& end,
	float t) {
	const float oneMinusT = 1.0f - t;
	const float startWeight = oneMinusT * oneMinusT * oneMinusT;
	const float control1Weight = 3.0f * oneMinusT * oneMinusT * t;
	const float control2Weight = 3.0f * oneMinusT * t * t;
	const float endWeight = t * t * t;
	return {
		start.x * startWeight + control1.x * control1Weight + control2.x * control2Weight + end.x * endWeight,
		start.y * startWeight + control1.y * control1Weight + control2.y * control2Weight + end.y * endWeight,
		start.z * startWeight + control1.z * control1Weight + control2.z * control2Weight + end.z * endWeight,
	};
}

}

GamePlayScene::GamePlayScene() = default;
GamePlayScene::~GamePlayScene() = default;

void GamePlayScene::Initialize() {
	GameSettings courseSettings;
	std::string courseSettingsError;
	LoadGameSettings(courseSettings, courseSettingsError);
	// 曲がり角は必要な分を先読みし、同じ結果を描画・灯籠・判定で共有する。
	PrototypeCourse::Initialize(courseSettings.prototypeTurnMin, courseSettings.prototypeTurnMax);
	prototypeTurnChecked_ = false;
	prototypeApproachChecked_ = false;
	// ゲームで使用する画像・カメラを準備する。
	object3dCommon_ = Object3dCommon::GetInstance();
	// 仮背景として、祟りの雰囲気に合う暗い夜色にする。
	object3dCommon_->GetDxCommon()->SetClearColor(0.015f, 0.02f, 0.04f, 1.0f);
	TextureManager::GetInstance()->LoadTexture("resources/uvChecker.png");
	TextureManager::GetInstance()->LoadTexture("resources/life.png");
	TextureManager::GetInstance()->LoadTexture("resources/startRun.png");
	TextureManager::GetInstance()->LoadTexture("resources/scene/handL.png");
	TextureManager::GetInstance()->LoadTexture("resources/scene/handR.png");
	TextureManager::GetInstance()->LoadTexture("resources/monsterBall.png");
	TextureManager::GetInstance()->LoadTexture("resources/tutorial.png");
	TextureManager::GetInstance()->LoadTexture("resources/gageIn.png");
	TextureManager::GetInstance()->LoadTexture("resources/gageOut.png");
	TextureManager::GetInstance()->LoadTexture("resources/forTitle.png");
	TextureManager::GetInstance()->LoadTexture("resources/number.png");
	TextureManager::GetInstance()->LoadTexture("resources/human/white.png");
	// 右折地点へ近づいた時だけ表示する仮の矢印。
	for (int i = 0; i < 3; ++i) {
		auto cue = std::make_unique<Sprite>();
		cue->Initialize(SpriteCommon::GetInstance(), "resources/human/white.png");
		cue->SetPosition(i == 0 ? Math::Vector2{ 640.0f, 150.0f } : (i == 1 ? Math::Vector2{ 680.0f, 141.0f } : Math::Vector2{ 680.0f, 159.0f }));
		cue->SetSize(i == 0 ? Math::Vector2{ 90.0f, 10.0f } : Math::Vector2{ 34.0f, 10.0f });
		cue->SetRotation({ 0.0f, 0.0f, i == 0 ? 0.0f : (i == 1 ? 0.785398f : -0.785398f) });
		cue->SetColor({ 1.0f, 0.75f, 0.22f, 0.9f });
		cue->Update();
		prototypeTurnCue_.push_back(std::move(cue));
	}
	camera_ = std::make_unique<Camera>();
	#ifdef USE_IMGUI
	// デバッグハブでは中央のビューポートの縦横比で描画する。
	// これを入れないと、中央表示にした時だけ3Dモデルが横につぶれて見える。
	const DebugLayout::Rect gameView = DebugLayout::GetGameViewRect(
		{ static_cast<float>(WinApp::kClientWidth), static_cast<float>(WinApp::kClientHeight) });
	camera_->SetAspectRatio(gameView.width / gameView.height);
	#endif
	// 最初はプレイヤーの顔を正面から映す。
	camera_->SetRotate(kOpeningCameraRotation);
	camera_->SetTranslate(kOpeningCameraPosition);
	object3dCommon_->SetDefaultCamera(camera_.get());
	camera_->Update();
	// プレイヤーの残りHPを表示するスプライトを作る。
	for (uint32_t i = 0; i < 3; ++i) {
		auto sprite = std::make_unique<Sprite>();
		sprite->Initialize(SpriteCommon::GetInstance(), "resources/life.png");
		sprite->SetPosition({ 35.0f + 50.0f * i, 50.0f });
		sprite->SetSize({ 36.0f, 72.0f });
		sprite->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		hpSprites_.push_back(std::move(sprite));
	}
	// プレイヤーとコース、障害物に必要なモデルを読み込む。
	ModelManager::GetInstance()->LoadModel("Player/run.glb");
	ModelManager::GetInstance()->LoadModel("Ghost.gltf");
	ModelManager::GetInstance()->LoadModel("road.obj");
	ModelManager::GetInstance()->LoadModel("building/k_ryu_shizumi_tourou.glb");
	ModelManager::GetInstance()->LoadModel("maruta.obj");
	ModelManager::GetInstance()->LoadModel("miniSoul.obj");
	ModelManager::GetInstance()->LoadModel("healOhuda.obj");
	ModelManager::GetInstance()->LoadModel("tree.obj");
	ModelManager::GetInstance()->LoadModel("building/k_machiya_a.glb");
	ModelManager::GetInstance()->LoadModel("building/k_hei.glb");
	ModelManager::GetInstance()->LoadModel("building/yn_nature_log.glb");
	ModelManager::GetInstance()->LoadModel("building/yn_nature_cedar.glb");
	ModelManager::GetInstance()->LoadModel("building/yn_trail_plaza.glb");
	ModelManager::GetInstance()->LoadModel("building/yn_terrain_hollow.glb");
	ModelManager::GetInstance()->LoadModel("building/k_ryu_samon.glb");
	ModelManager::GetInstance()->LoadModel("building/k_minato_banya.glb");
	ModelManager::GetInstance()->LoadModel("building/k_v_ne_torii.glb");
	animatedModel_ = ModelManager::GetInstance()->FindModel("Player/run.glb");
	ghostModel_ = ModelManager::GetInstance()->FindModel("Ghost.gltf");
	// ゲーム内の各管理オブジェクトを生成する。
	player_ = std::make_unique<Player>();
	player_->Initialize(object3dCommon_, input_);
	// ゲームを開始した時点で、最初の実績を記録する。
	AchievementManager::GetInstance().Unlock(AchievementId::FirstPlay);
	// スタート演出で、自機の後方から追ってくる祟りを表示する。
	ghostObject_ = std::make_unique<Object3d>();
	ghostObject_->Initialize(object3dCommon_);
	ghostObject_->SetModel("Ghost.gltf");
	ghostObject_->SetScale(kGhostScale);
	ghostObject_->SetRotate({ 0.0f, 0.0f, 0.0f });
	ghostObject_->SetTranslate(kGhostOpeningPosition);
	courseManager_ = std::make_unique<CourseManager>();
	courseManager_->Initialize(object3dCommon_);
	coursePatternManager_ = std::make_unique<CoursePatternManager>();
	coursePatternManager_->Initialize(object3dCommon_);
	forestManager_ = std::make_unique<ForestManager>();
	forestManager_->Initialize(object3dCommon_);
	animation_ = LoadAnimationFile("resources/Player", "run.glb", "Armature|mixamo.com|Layer0");
	jumpAnimation_ = LoadAnimationFile("resources/Player", "jump.glb", "Armature|mixamo.com|Layer0.001");
	deathAnimation_ = LoadAnimationFile("resources/Player", "death.glb", "Armature|mixamo.com|Layer0.002");
	ghostAnimation_ = LoadAnimationFile("resources", "Ghost.gltf", "Fast_Flying");
	// 演出中に描画できるよう、各3Dオブジェクトの行列だけ先に作る。
	player_->Update();
	ghostObject_->Update();
	courseManager_->UpdateTransformOnly();
	coursePatternManager_->Update(kGameplayCameraPosition.z, 0.0f, kDeltaTime);
	openingCameraTime_ = 0.0f;
	playerDustEmitTime_ = 0.0f;
	fogEmitTime_ = 0.0f;
	openingFogTime_ = 0.0f;
	ParticleManager::GetInstance()->Clear();
	animationTime_ = 0.0f;
	animationTime_ = 0.0f;
	gameplayStarted_ = false;
	soulCollectedCount_ = 0;
	score_ = 0;
	InitializeStartRunEffect();
	InitializeSceneReveal();
	InitializeGameUi();
	InitializeScoreUi();
	InitializeGameOverEffect();
}

void GamePlayScene::Finalize() {
	PrototypeCourse::enabled = false;
	// シーンで生成したオブジェクトと音声を解放する。
	player_->Finalize();
	courseManager_->Finalize();
	coursePatternManager_->Finalize();
	forestManager_->Finalize();
	player_.reset();
	ghostObject_.reset();
	ghostModel_ = nullptr;
	courseManager_.reset();
	coursePatternManager_.reset();
	forestManager_.reset();
	hpSprites_.clear();
	startRunSprites_.clear();
	startRunAppearRanks_.clear();
	revealLeftSprite_.reset();
	revealRightSprite_.reset();
	tutorialSprite_.reset();
	spiritGaugeBackSprite_.reset();
	spiritGaugeFillSprite_.reset();
	nightTintSprite_.reset();
	returnTitleSprite_.reset();
	prototypeTurnCue_.clear();
	scoreDigitSprites_.clear();
	deathHandStamps_.clear();
	gameOverTintSprite_.reset();
	gameOverFadeSprite_.reset();
	camera_.reset();
}

void GamePlayScene::Update() {
#ifdef USE_IMGUI
	// 中央をゲーム画面として残し、調整項目は外周の固定パネルにまとめる。
	DrawDebugToolbar();
	DebugLayout::BeginPanel("Inspector", DebugLayout::Panel::Right);
	ImGui::SeparatorText("Player");
	player_->DrawImGuiContent();
	ImGui::SeparatorText("Camera");
	ImGui::PushID("Camera");
	ImGui::TextDisabled("Offsets follow the course direction; gameplay only.");
	ImGui::DragFloat3("Position Offset", &gameplayCameraOffset_.x, 0.1f);
	ImGui::DragFloat3("Rotation Offset (rad)", &gameplayCameraRotation_.x, 0.01f);
	if (ImGui::Button("Reset Gameplay Camera")) {
		gameplayCameraOffset_ = kGameplayCameraPosition;
		gameplayCameraRotation_ = kGameplayCameraRotation;
	}
	ImGui::PopID();
	ParticleManager::GetInstance()->DrawImGuiContent();
	ImGui::End();
	courseManager_->DrawImGui();
	forestManager_->DrawImGui(courseManager_->GetRunDistance(), camera_->GetTranslate().z);
	if (debugPaused_) {
		if (gameplayStarted_ && gameOverPhase_ == GameOverPhase::None) {
			ApplyGameplayCamera();
			player_->UpdateTransformOnly();
			ghostObject_->Update();
			courseManager_->UpdateTransformOnly();
			coursePatternManager_->UpdateTransformOnly();
			forestManager_->UpdateTransformOnly();
		}
		return;
	}
#endif
	// 体験版では、いつでもTキーでタイトルへ戻れるようにする。
	if (input_->Pushkey(DIK_T)) {
		sceneManager_->SetNextScene(std::make_unique<TitleScene>());
		return;
	}
	if (gameOverPhase_ != GameOverPhase::None) {
		UpdateGameOverSequence();
		ParticleManager::GetInstance()->Update(camera_->GetViewProjectionMatrix());
		return;
	}
	// 空中ではジャンプモーションを一度再生し、着地したら走行に戻す。
	if (animatedModel_) {
		const bool jumping = !player_->IsGrounded();
		if (jumping && jumpAnimation_.duration > 0.0f) {
			if (!wasJumping_) { jumpAnimationTime_ = 0.0f; }
			// ジャンプの滞空時間（約0.62秒）にモーションを合わせる。
			jumpAnimationTime_ = (std::min)(jumpAnimation_.duration, jumpAnimationTime_ + kDeltaTime * jumpAnimation_.duration / 0.62f);
			animatedModel_->UpdateSkeleton(jumpAnimation_, jumpAnimationTime_);
		} else if (animation_.duration > 0.0f) {
			animationTime_ = std::fmod(animationTime_ + kDeltaTime, animation_.duration);
			animatedModel_->UpdateSkeleton(animation_, animationTime_);
		}
		wasJumping_ = jumping;
	}
	// 祟りの飛行モーションを繰り返し再生する。
	if (ghostModel_ && ghostAnimation_.duration > 0.0f) {
		ghostAnimationTime_ = std::fmod(ghostAnimationTime_ + kDeltaTime, ghostAnimation_.duration);
		ghostModel_->UpdateSkeleton(ghostAnimation_, ghostAnimationTime_);
	}

	// カメラ演出が終わるまではコースと障害物を動かさない。
	if (!gameplayStarted_) {
		UpdateGameUi();
		// 説明を読んでいる間は開始演出を進めず、読み終わってからカメラを動かす。
		if (tutorialActive_) {
			camera_->Update();
			player_->UpdateTransformOnly();
			// 追跡される最初の画面から、足元の砂ぼこりを見せる。
			UpdateOpeningParticles();
			// 演出中も森の背景を最初から準備し、視点切り替え時の出現を防ぐ。
			forestManager_->Update(camera_->GetTranslate().z, 0.0f, 0.0f);
			for (const auto& sprite : hpSprites_) { sprite->Update(); }
			return;
		}
		UpdateOpeningCamera();
		UpdateStartRunEffect();
		camera_->Update();
		// 自機は移動させず、移動中のカメラだけを描画へ反映する。
		player_->UpdateTransformOnly();
		UpdateOpeningParticles();
		UpdateGhost();
		// 床は流すが、演出中は再配置を止めて画面内で消えるのを防ぐ。
		courseManager_->Update(camera_->GetTranslate().z, false);
		// カメラが動くオープニング中も、床と同じ速度で木を流す。
		forestManager_->Update(
			camera_->GetTranslate().z, courseManager_->GetMoveSpeed(), 0.0f);
		for (const auto& sprite : hpSprites_) { sprite->Update(); }
		UpdateSceneReveal();
		return;
	}

	// 論理座標は従来のレーンを維持し、描画座標とカメラを直角コースへ変換する。
	PrototypeCourse::enabled = true;
	if (PrototypeCourse::Advance(courseManager_->GetRunDistance())) {
		prototypeTurnChecked_ = false;
		prototypeApproachChecked_ = false;
	}
	const auto& turn = PrototypeCourse::CurrentTurn();
	for (size_t i = 0; i < prototypeTurnCue_.size(); ++i) {
		const float direction = static_cast<float>(turn.direction);
		prototypeTurnCue_[i]->SetPosition({ 640.0f + (i == 0 ? 0.0f : 40.0f * direction),
			i == 0 ? 150.0f : (i == 1 ? 141.0f : 159.0f) });
		const float angle = i == 0 ? 0.0f : (i == 1 ? 0.785398f : -0.785398f);
		prototypeTurnCue_[i]->SetRotation({ 0.0f, 0.0f, angle * direction });
		prototypeTurnCue_[i]->Update();
	}
	ApplyGameplayCamera();
	// カメラ・プレイヤー・コース・障害物を順番に更新する。
	camera_->Update();
	player_->Update(coursePatternManager_->GetSupportHeight(player_->GetPosition()));
	// 手前の灯籠列でも通過レーンを判定する。既存の無敵時間で二重被弾を防ぐ。
	if (!prototypeApproachChecked_ && PrototypeCourse::runDistance >= turn.distance - PrototypeCourse::kTurnApproachOffset) {
		prototypeApproachChecked_ = true;
		if (!PrototypeCourse::IsTrialTurn(turn) && player_->GetPosition().x * static_cast<float>(turn.direction) < 1.0f) { player_->OnCollision(); }
	}
	if (!prototypeTurnChecked_ && PrototypeCourse::runDistance >= turn.distance) {
		prototypeTurnChecked_ = true;
		// 曲がる側以外なら既存の被弾処理を呼ぶ。確認用無敵の設定は維持する。
		if (!PrototypeCourse::IsTrialTurn(turn) && player_->GetPosition().x * static_cast<float>(turn.direction) < 1.0f) { player_->OnCollision(); }
	}
	player_->UpdateSpirit(kDeltaTime);
	if (player_->IsDead()) {
		StartGameOverSequence();
		return;
	}
	UpdateGhost();
	courseManager_->Update(kGameplayCameraPosition.z);
	if (courseManager_->GetRunDistance() >= 10.0f) {
		AchievementManager::GetInstance().Unlock(AchievementId::Run10Meters);
	}
	// 暫定スコア: 進んだ距離 1 ごとに1点、魂1個につき10点。
	score_ = static_cast<int>(courseManager_->GetRunDistance()) + soulCollectedCount_ * 10;
	UpdateScoreUi();
	coursePatternManager_->Update(kGameplayCameraPosition.z, courseManager_->GetMoveSpeed(), kDeltaTime);
	forestManager_->Update(
		kGameplayCameraPosition.z, courseManager_->GetMoveSpeed(), courseManager_->GetRunDistance());
	// 無敵中でなければ障害物との当たり判定を行う。
	if (!player_->IsInvincible() && coursePatternManager_->CheckCollision(player_->GetPosition())) {
		player_->OnCollision();
		if (player_->IsDead()) {
			StartGameOverSequence();
			return;
		}
	}
	// 魂は霊力を回復し、回復お札は失ったお札を1枚戻す。
	switch (coursePatternManager_->CheckCollection(player_->GetPosition())) {
	case ItemType::MiniSoul:
		// 小さな魂はコイン感覚で連続取得するため、回復量は控えめにする。
		player_->RecoverSpirit(4.0f);
		++soulCollectedCount_;
		if (soulCollectedCount_ >= 5) {
			AchievementManager::GetInstance().Unlock(AchievementId::CollectFiveSouls);
		}
		score_ = static_cast<int>(courseManager_->GetRunDistance()) + soulCollectedCount_ * 10;
		UpdateScoreUi();
		break;
	case ItemType::HealOhuda:
		if (player_->GetHp() < 3) {
			player_->RecoverHp();
		} else {
			player_->RecoverSpirit(45.0f);
		}
		break;
	case ItemType::None:
		break;
	}
	// HP表示とゲーム開始時の画面開放演出を更新する。
	for (const auto& sprite : hpSprites_) { sprite->Update(); }
	UpdateGameUi();
	UpdateStartRunEffect();
	UpdateSceneReveal();
	UpdateGameplayParticles();
}

void GamePlayScene::ApplyGameplayCamera() {
	const float heading = PrototypeCourse::CameraHeading();
	const float sine = std::sin(heading);
	const float cosine = std::cos(heading);
	camera_->SetTranslate({ cosine * gameplayCameraOffset_.x + sine * gameplayCameraOffset_.z,
		gameplayCameraOffset_.y, -sine * gameplayCameraOffset_.x + cosine * gameplayCameraOffset_.z });
	camera_->SetRotate({ gameplayCameraRotation_.x, heading + gameplayCameraRotation_.y, gameplayCameraRotation_.z });
	camera_->Update();
}

void GamePlayScene::DrawDebugToolbar() {
#ifdef USE_IMGUI
	DebugLayout::BeginPanel("Debug Hub", DebugLayout::Panel::Toolbar);
	ImGui::TextColored({ 0.40f, 0.90f, 1.0f, 1.0f }, "GAME VIEW");
	ImGui::SameLine();
	ImGui::TextDisabled("  Center is the live game.  Parameters stay in the panels around it.");
	ImGui::SameLine();
	ImGui::Dummy({ 18.0f, 0.0f });
	ImGui::SameLine();
	if (ImGui::Button(debugPaused_ ? "Resume" : "Pause")) {
		debugPaused_ = !debugPaused_;
	}
	ImGui::SameLine();
	if (ImGui::Button("Restart Scene")) {
		sceneManager_->SetNextScene(std::make_unique<GamePlayScene>());
	}
	ImGui::SameLine();
	if (ImGui::Button("Title (T)")) {
		sceneManager_->SetNextScene(std::make_unique<TitleScene>());
	}
	ImGui::SameLine();
	ImGui::Dummy({ 12.0f, 0.0f });
	ImGui::SameLine();
	ImGui::Text("Distance %.0fm   Souls %d   Score %d", courseManager_->GetRunDistance(), soulCollectedCount_, score_);
	ImGui::SameLine();
	ImGui::Text("FPS %.1f", ImGui::GetIO().Framerate);
	ImGui::End();
#endif
}

void GamePlayScene::UpdateGameplayParticles() {
	// 足元の砂ぼこりは、走行中だけ短い間隔で出す。
	playerDustEmitTime_ += kDeltaTime;
	if (playerDustEmitTime_ >= 0.06f) {
		Math::Vector3 dustPosition = player_->GetPosition();
		dustPosition.y += 0.08f;
		dustPosition.z -= 0.20f;
		ParticleManager::GetInstance()->Emit("dust", dustPosition, 4);
		playerDustEmitTime_ -= 0.06f;
	}

	// 霧は道路の左右・中央・奥行きに同時に出し、ステージ全体を包む。
	fogEmitTime_ += kDeltaTime;
	if (fogEmitTime_ >= 0.25f) {
		const float distance = courseManager_->GetRunDistance();
		for (int index = 0; index < 6; ++index) {
			const float x = -7.0f + static_cast<float>(index) * 2.8f +
				std::sin(distance * 0.17f + static_cast<float>(index)) * 0.8f;
			const float z = 4.0f + std::fmod(distance * 0.47f + static_cast<float>(index) * 4.7f, 25.0f);
			const float y = 0.48f + static_cast<float>(index % 2) * 0.22f;
			ParticleManager::GetInstance()->Emit("fog", { x, y, z }, 1);
		}
		fogEmitTime_ -= 0.25f;
	}

	ParticleManager::GetInstance()->Update(camera_->GetViewProjectionMatrix());
}

void GamePlayScene::UpdateOpeningParticles() {
	// オープニングは、遠くに少量の霧から始めて、操作開始へ向けて徐々に広げる。
	openingFogTime_ += kDeltaTime;
	const float openingDuration = kTutorialHoldDuration + kOpeningHoldDuration + kOpeningMoveDuration;
	const float fogProgress = std::clamp(openingFogTime_ / openingDuration, 0.0f, 1.0f);

	// 足元の砂ぼこりは、追跡されている最初の場面から継続する。
	playerDustEmitTime_ += kDeltaTime;
	if (playerDustEmitTime_ >= 0.06f) {
		Math::Vector3 dustPosition = player_->GetPosition();
		dustPosition.y += 0.08f;
		dustPosition.z -= 0.20f;
		ParticleManager::GetInstance()->Emit("dust", dustPosition, 4);
		playerDustEmitTime_ -= 0.06f;
	}

	// 最初は約1.2秒に1枚、終盤は0.4秒ごとに3枚まで増やす。
	const float fogInterval = 1.20f - 0.80f * fogProgress;
	fogEmitTime_ += kDeltaTime;
	if (fogEmitTime_ >= fogInterval) {
		const int fogCount = fogProgress < 0.35f ? 1 : (fogProgress < 0.70f ? 2 : 3);
		const Math::Vector3 cameraPosition = camera_->GetTranslate();
		const float cameraYaw = camera_->GetRotate().y;
		const float forwardX = std::sin(cameraYaw);
		const float forwardZ = std::cos(cameraYaw);
		const float sideX = forwardZ;
		const float sideZ = -forwardX;
		const float spread = 1.0f + fogProgress * 4.5f;

		for (int index = 0; index < fogCount; ++index) {
			const float centeredIndex = static_cast<float>(index) - static_cast<float>(fogCount - 1) * 0.5f;
			const float sideOffset = centeredIndex * spread;
			const float depth = 7.0f + static_cast<float>(index) * 3.0f;
			const float wave = std::sin(openingFogTime_ * 1.8f + static_cast<float>(index)) * 0.6f;
			ParticleManager::GetInstance()->Emit("fog", {
				cameraPosition.x + forwardX * depth + sideX * (sideOffset + wave),
				0.48f + static_cast<float>(index % 2) * 0.22f,
				cameraPosition.z + forwardZ * depth + sideZ * (sideOffset + wave),
			}, 1);
		}
		fogEmitTime_ -= fogInterval;
	}
	ParticleManager::GetInstance()->Update(camera_->GetViewProjectionMatrix());
}

void GamePlayScene::UpdateGhost() {
	if (!ghostObject_) {
		return;
	}

	// 正面カメラでは自機の後ろに見せ、カメラが回り込む間に後方へ下げる。
	// 操作開始後はカメラより後ろにいるため、通常プレイの視界を塞がない。
	const float moveTime = openingCameraTime_ - kOpeningHoldDuration;
	const float t = std::clamp(moveTime / kOpeningMoveDuration, 0.0f, 1.0f);
	const float eased = SmoothStep(t);
	Math::Vector3 position = LerpVector3(kGhostOpeningPosition, kGhostHiddenPosition, eased);
	position.y += std::sin(ghostAnimationTime_ * 3.0f) * 0.08f;
	ghostObject_->SetTranslate(position);
	ghostObject_->Update();
}

void GamePlayScene::UpdateOpeningCamera() {
	openingCameraTime_ += kDeltaTime;

	// 正面から右側を回り、後方まで1本の曲線で止まらずに移動する。
	const float moveTime = openingCameraTime_ - kOpeningHoldDuration;
	const float t = std::clamp(moveTime / kOpeningMoveDuration, 0.0f, 1.0f);
	const float eased = SmoothStep(t);
	const Math::Vector3 cameraPosition = CubicBezierVector3(
		kOpeningCameraPosition,
		kOpeningControlPoint1,
		kOpeningControlPoint2,
		kGameplayCameraPosition,
		eased);
	const Math::Vector3 cameraRotation = LerpVector3(
		kOpeningCameraRotation,
		kGameplayCameraRotationForOpening,
		eased);
	camera_->SetTranslate(cameraPosition);
	camera_->SetRotate(cameraRotation);

	if (t >= 1.0f) {
		camera_->SetTranslate(kGameplayCameraPosition);
		camera_->SetRotate(kGameplayCameraRotation);
		gameplayStarted_ = true;
	}
}

void GamePlayScene::InitializeStartRunEffect() {
	startRunSprites_.clear();
	startRunSprites_.reserve(kStartRunLayouts.size());
	startRunAppearRanks_.assign(kStartRunLayouts.size(), 0);

	// 同じ配置でも、出現する順番はゲーム開始ごとに変える。
	std::vector<size_t> appearOrder(kStartRunLayouts.size());
	std::iota(appearOrder.begin(), appearOrder.end(), size_t{0});
	static std::mt19937 randomEngine(std::random_device{}());
	std::shuffle(appearOrder.begin(), appearOrder.end(), randomEngine);
	for (size_t rank = 0; rank < appearOrder.size(); ++rank) {
		startRunAppearRanks_[appearOrder[rank]] = rank;
	}

	for (const StartRunLayout& layout : kStartRunLayouts) {
		auto sprite = std::make_unique<Sprite>();
		sprite->Initialize(SpriteCommon::GetInstance(), "resources/startRun.png");
		sprite->SetPosition(layout.position);
		sprite->SetSize(layout.size);
		sprite->SetRotation({ 0.0f, 0.0f, layout.rotation });
		sprite->SetColor({ 1.0f, 1.0f, 1.0f, 0.0f });
		sprite->Update();
		startRunSprites_.push_back(std::move(sprite));
	}

	startRunFadeTime_ = 0.0f;
	startRunEffectActive_ = true;
}

void GamePlayScene::UpdateStartRunEffect() {
	if (!startRunEffectActive_) {
		return;
	}

	float fadeAlpha = 1.0f;
	if (gameplayStarted_) {
		startRunFadeTime_ += kDeltaTime;
		fadeAlpha = 1.0f - std::clamp(
			startRunFadeTime_ / kStartRunFadeDuration, 0.0f, 1.0f);
	}

	const float effectTime = openingCameraTime_ + startRunFadeTime_;
	for (size_t i = 0; i < startRunSprites_.size(); ++i) {
		const StartRunLayout& layout = kStartRunLayouts[i];
		const float appearTime = kStartRunFirstAppearTime +
			kStartRunAppearInterval * static_cast<float>(startRunAppearRanks_[i]);
		const float age = openingCameraTime_ - appearTime;
		const float popT = std::clamp(age / kStartRunPopDuration, 0.0f, 1.0f);
		const float appearAlpha = age >= 0.0f ? SmoothStep(popT) : 0.0f;
		const float pulse = 1.0f + 0.025f *
			std::sin(effectTime * 8.0f + static_cast<float>(i) * 1.7f);
		const float popScale = (0.80f + 0.20f * SmoothStep(popT)) * pulse;
		const float shakeX = 2.0f *
			std::sin(effectTime * 11.0f + static_cast<float>(i));
		const float shakeY = 1.5f *
			std::cos(effectTime * 9.0f + static_cast<float>(i) * 1.3f);

		Sprite* sprite = startRunSprites_[i].get();
		sprite->SetPosition({
			layout.position.x + shakeX,
			layout.position.y + shakeY,
		});
		sprite->SetSize({
			layout.size.x * popScale * kStartRunSizeScale,
			layout.size.y * popScale * kStartRunSizeScale,
		});
		sprite->SetRotation({
			0.0f,
			0.0f,
			layout.rotation + 0.012f * std::sin(effectTime * 7.0f + static_cast<float>(i)),
		});
		sprite->SetColor({ 1.0f, 1.0f, 1.0f, appearAlpha * fadeAlpha });
		sprite->Update();
	}

	if (gameplayStarted_ && fadeAlpha <= 0.0f) {
		startRunEffectActive_ = false;
	}
}

void GamePlayScene::InitializeSceneReveal() {
	// 画面を左右半分ずつ覆う黒いスプライトを作る。
	revealLeftSprite_ = CreateColorOverlay({ 320.0f, 360.0f }, { 640.0f, 720.0f }, { 0.0f, 0.0f, 0.0f, 1.0f });
	revealRightSprite_ = CreateColorOverlay({ 960.0f, 360.0f }, { 640.0f, 720.0f }, { 0.0f, 0.0f, 0.0f, 1.0f });

	sceneRevealTime_ = 0.0f;
	sceneRevealActive_ = true;
	revealLeftSprite_->Update();
	revealRightSprite_->Update();
}

void GamePlayScene::InitializeGameUi() {
	// 3Dを描いたあとにだけ重ねる夜色。UIはこのあとに描くため、読みやすさは保つ。
	nightTintSprite_ = CreateColorOverlay({ 640.0f, 360.0f }, { 1280.0f, 720.0f }, { 0.03f, 0.08f, 0.16f, 0.28f });
	nightTintSprite_->Update();

	// スコアの下に置き、ゲーム中でもタイトルへ戻れることを知らせる。
	returnTitleSprite_ = std::make_unique<Sprite>();
	returnTitleSprite_->Initialize(SpriteCommon::GetInstance(), "resources/forTitle.png");
	returnTitleSprite_->SetPosition({ 1165.0f, 145.0f });
	returnTitleSprite_->SetSize({ 180.0f, 40.0f });
	returnTitleSprite_->SetColor({ 0.80f, 0.88f, 0.92f, 0.80f });
	returnTitleSprite_->Update();

	tutorialSprite_ = std::make_unique<Sprite>();
	tutorialSprite_->Initialize(SpriteCommon::GetInstance(), "resources/tutorial.png");
	tutorialSprite_->SetPosition({ 640.0f, 360.0f });
	tutorialSprite_->SetSize({ 800.0f, 360.0f });
	tutorialSprite_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
	tutorialSprite_->Update();

	// 灰色の背景の上へ、左端を固定した霊力の中身を重ねる。
	spiritGaugeBackSprite_ = std::make_unique<Sprite>();
	spiritGaugeBackSprite_->Initialize(SpriteCommon::GetInstance(), "resources/gageOut.png");
	spiritGaugeBackSprite_->SetAnchorPoint({ 0.0f, 0.5f });
	spiritGaugeBackSprite_->SetPosition({ 35.0f, 130.0f });
	spiritGaugeBackSprite_->SetSize({ 360.0f, 45.0f });
	spiritGaugeBackSprite_->Update();

	spiritGaugeFillSprite_ = std::make_unique<Sprite>();
	spiritGaugeFillSprite_->Initialize(SpriteCommon::GetInstance(), "resources/gageIn.png");
	spiritGaugeFillSprite_->SetAnchorPoint({ 0.0f, 0.5f });
	spiritGaugeFillSprite_->SetPosition({ 45.0f, 130.0f });
	spiritGaugeFillSprite_->SetSize({ kSpiritGaugeFillWidth, 35.0f });
	spiritGaugeFillSprite_->Update();

	tutorialFadeTime_ = 0.0f;
	tutorialActive_ = true;
}

void GamePlayScene::UpdateGameUi() {
	const float spiritRatio = player_ ? player_->GetSpiritRatio() : 0.0f;
	spiritGaugeFillSprite_->SetSize({ kSpiritGaugeFillWidth * spiritRatio, 35.0f });
	spiritGaugeBackSprite_->Update();
	spiritGaugeFillSprite_->Update();

	if (!tutorialActive_) {
		return;
	}

	tutorialFadeTime_ += kDeltaTime;
	const float fadeTime = tutorialFadeTime_ - kTutorialHoldDuration;
	const float alpha = 1.0f - std::clamp(fadeTime / kTutorialFadeDuration, 0.0f, 1.0f);
	tutorialSprite_->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
	tutorialSprite_->Update();
	if (alpha <= 0.0f) {
		tutorialActive_ = false;
	}
}

void GamePlayScene::InitializeScoreUi() {
	// number.pngは横10分割（0〜9）、1文字100pxのスプライトシート。
	constexpr int kScoreDigitCount = 6;
	constexpr float kDigitSize = 48.0f;
	constexpr float kDigitStartX = 1000.0f;
	constexpr float kDigitY = 55.0f;

	scoreDigitSprites_.reserve(kScoreDigitCount);
	for (int i = 0; i < kScoreDigitCount; ++i) {
		auto digit = std::make_unique<Sprite>();
		digit->Initialize(SpriteCommon::GetInstance(), "resources/number.png");
		digit->SetPosition({ kDigitStartX + kDigitSize * i, kDigitY });
		digit->SetSize({ kDigitSize, kDigitSize });
		digit->SetTextureSize({ 100.0f, 100.0f });
		digit->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		scoreDigitSprites_.push_back(std::move(digit));
	}
	UpdateScoreUi();
}

void GamePlayScene::UpdateScoreUi() {
	int divisor = 100000;
	for (const auto& sprite : scoreDigitSprites_) {
		const int digit = (score_ / divisor) % 10;
		sprite->SetTextureLeftTop({ static_cast<float>(digit * 100), 0.0f });
		sprite->SetTextureSize({ 100.0f, 100.0f });
		sprite->Update();
		divisor /= 10;
	}
}

void GamePlayScene::UpdateSceneReveal() {
	if (!sceneRevealActive_) {
		return;
	}

	// 黒いスプライトを中央から左右へ動かしてゲーム画面を見せる。
	constexpr float kRevealDuration = 0.85f;
	sceneRevealTime_ += kDeltaTime;
	const float t = std::clamp(sceneRevealTime_ / kRevealDuration, 0.0f, 1.0f);
	const float eased = SmoothStep(t);

	revealLeftSprite_->SetPosition({ 320.0f - 650.0f * eased, 360.0f });
	revealRightSprite_->SetPosition({ 960.0f + 650.0f * eased, 360.0f });
	revealLeftSprite_->Update();
	revealRightSprite_->Update();

	if (t >= 1.0f) {
		sceneRevealActive_ = false;
	}
}

void GamePlayScene::InitializeGameOverEffect() {
	// 白画像を着色し、暗い赤のフラッシュと最後の暗転に使う。
	gameOverTintSprite_ = CreateColorOverlay({ 640.0f, 360.0f }, { 1280.0f, 720.0f }, { 0.32f, 0.0f, 0.0f, 0.0f });
	gameOverTintSprite_->Update();

	gameOverFadeSprite_ = CreateColorOverlay({ 640.0f, 360.0f }, { 1280.0f, 720.0f }, { 0.0f, 0.0f, 0.0f, 0.0f });
	gameOverFadeSprite_->Update();

	deathHandStamps_.clear();
	deathHandStamps_.reserve(kDeathHandCount);
	constexpr float kCellWidth = 1280.0f / static_cast<float>(kDeathHandColumns);
	constexpr float kCellHeight = 720.0f / static_cast<float>(kDeathHandRows);
	for (int i = 0; i < kDeathHandCount; ++i) {
		DeathHandStamp stamp{};
		stamp.sprite = std::make_unique<Sprite>();
		stamp.sprite->Initialize(
			SpriteCommon::GetInstance(),
			NextDeathHandRandom01() < 0.5f ? "resources/scene/handL.png" : "resources/scene/handR.png");

		const int column = i % kDeathHandColumns;
		const int row = i / kDeathHandColumns;
		const float jitterX = (NextDeathHandRandom01() - 0.5f) * kCellWidth * 0.90f;
		const float jitterY = (NextDeathHandRandom01() - 0.5f) * kCellHeight * 0.80f;
		const float size = 300.0f + NextDeathHandRandom01() * 200.0f;
		stamp.baseSize = { size, size };
		stamp.appearTime = NextDeathHandRandom01() * 0.62f;
		stamp.sprite->SetPosition({
			(static_cast<float>(column) + 0.5f) * kCellWidth + jitterX,
			(static_cast<float>(row) + 0.5f) * kCellHeight + jitterY,
		});
		stamp.sprite->SetRotation({
			0.0f,
			0.0f,
			-0.75f + NextDeathHandRandom01() * 1.50f,
		});
		stamp.sprite->SetSize({ size * 0.65f, size * 0.65f });
		stamp.sprite->SetColor({ 1.0f, 1.0f, 1.0f, 0.0f });
		stamp.sprite->Update();
		deathHandStamps_.push_back(std::move(stamp));
	}

	gameOverPhase_ = GameOverPhase::None;
	gameOverPhaseTime_ = 0.0f;
}

void GamePlayScene::StartGameOverSequence() {
	// 即座にシーンを変えず、最後の被弾を見せてから暗転する。
	gameOverPhase_ = GameOverPhase::Impact;
	gameOverPhaseTime_ = 0.0f;
	deathAnimationTime_ = 0.0f;
	player_->BeginDeathAnimation();
	if (animatedModel_ && deathAnimation_.duration > 0.0f) {
		animatedModel_->UpdateSkeleton(deathAnimation_, 0.0f);
	}
	startRunEffectActive_ = false;
	sceneRevealActive_ = false;
}

void GamePlayScene::UpdateGameOverSequence() {
	gameOverPhaseTime_ += kDeltaTime;
	float redAlpha = 0.0f;
	float blackAlpha = 0.0f;
	const float pathHeading = PrototypeCourse::CameraHeading();
	const Math::Vector3 gameOverCamera = { -10.0f * std::sin(pathHeading), kGameplayCameraPosition.y, -10.0f * std::cos(pathHeading) };

	switch (gameOverPhase_) {
	case GameOverPhase::Impact: {
		const float t = std::clamp(gameOverPhaseTime_ / kDeathImpactDuration, 0.0f, 1.0f);
		const float shake = (1.0f - t) * 0.16f;
		camera_->SetTranslate({
			gameOverCamera.x + std::sin(gameOverPhaseTime_ * 85.0f) * shake,
			gameOverCamera.y + std::cos(gameOverPhaseTime_ * 73.0f) * shake,
			gameOverCamera.z,
		});
		redAlpha = (1.0f - t) * 0.60f;
		player_->UpdateTransformOnly();
		if (t >= 1.0f) {
			gameOverPhase_ = GameOverPhase::Falling;
			gameOverPhaseTime_ = 0.0f;
			camera_->SetTranslate(gameOverCamera);
		}
		break;
	}
	case GameOverPhase::Falling: {
		const float duration = (std::max)(deathAnimation_.duration, kDeltaTime);
		deathAnimationTime_ = (std::min)(gameOverPhaseTime_, duration);
		const float t = std::clamp(deathAnimationTime_ / duration, 0.0f, 1.0f);
		if (animatedModel_) {
			animatedModel_->UpdateSkeleton(deathAnimation_, deathAnimationTime_);
		}
		player_->UpdateTransformOnly();
		redAlpha = 0.10f * (1.0f - t);
		if (t >= 1.0f) {
			gameOverPhase_ = GameOverPhase::Hold;
			gameOverPhaseTime_ = 0.0f;
		}
		break;
	}
	case GameOverPhase::Hold:
		if (animatedModel_) {
			animatedModel_->UpdateSkeleton(deathAnimation_, deathAnimation_.duration);
		}
		player_->UpdateTransformOnly();
		if (gameOverPhaseTime_ >= kDeathHoldDuration) {
			gameOverPhase_ = GameOverPhase::HandCover;
			gameOverPhaseTime_ = 0.0f;
		}
		break;
	case GameOverPhase::HandCover: {
		const float t = std::clamp(gameOverPhaseTime_ / kDeathHandCoverDuration, 0.0f, 1.0f);
		if (animatedModel_) {
			animatedModel_->UpdateSkeleton(deathAnimation_, deathAnimation_.duration);
		}
		player_->UpdateTransformOnly();
		redAlpha = SmoothStep(t) * 0.58f;
		UpdateDeathHands(gameOverPhaseTime_);
		if (t >= 1.0f) {
			gameOverPhase_ = GameOverPhase::FadeOut;
			gameOverPhaseTime_ = 0.0f;
		}
		break;
	}
	case GameOverPhase::FadeOut: {
		const float t = std::clamp(gameOverPhaseTime_ / kDeathFadeDuration, 0.0f, 1.0f);
		if (animatedModel_) {
			animatedModel_->UpdateSkeleton(deathAnimation_, deathAnimation_.duration);
		}
		player_->UpdateTransformOnly();
		redAlpha = 0.58f;
		blackAlpha = SmoothStep(t);
		UpdateDeathHands(kDeathHandCoverDuration);
		if (t >= 1.0f) {
			// 走行中に集めた記録をリザルト画面へ渡す。
			sceneManager_->SetNextScene(std::make_unique<GameOverScene>(
				static_cast<int>(courseManager_->GetRunDistance()), soulCollectedCount_, score_));
		}
		break;
	}
	case GameOverPhase::None:
		break;
	}

	camera_->Update();
	gameOverTintSprite_->SetColor({ 0.32f, 0.0f, 0.0f, redAlpha });
	gameOverTintSprite_->Update();
	gameOverFadeSprite_->SetColor({ 0.0f, 0.0f, 0.0f, blackAlpha });
	gameOverFadeSprite_->Update();
}

void GamePlayScene::UpdateDeathHands(float time) {
	constexpr float kStampPopDuration = 0.14f;
	for (DeathHandStamp& stamp : deathHandStamps_) {
		const float t = std::clamp(
			(time - stamp.appearTime) / kStampPopDuration, 0.0f, 1.0f);
		const float eased = SmoothStep(t);
		const float scale = 0.65f + eased * 0.35f;
		stamp.sprite->SetSize({ stamp.baseSize.x * scale, stamp.baseSize.y * scale });
		stamp.sprite->SetColor({ 1.0f, 1.0f, 1.0f, eased });
		stamp.sprite->Update();
	}
}

float GamePlayScene::NextDeathHandRandom01() {
	deathHandRandomState_ = deathHandRandomState_ * 1664525u + 1013904223u;
	return static_cast<float>((deathHandRandomState_ >> 8) & 0x00FFFFFFu) / 16777215.0f;
}

void GamePlayScene::Draw() {
	DirectXCommon* dxCommon = Object3dCommon::GetInstance()->GetDxCommon();
#ifdef USE_IMGUI
	// デバッグ中は、実際の3D／2Dゲーム画面も中央だけへ描画する。
	// ImGuiのパネルを重ねるだけではないため、周囲にゲーム画面が漏れない。
	const DebugLayout::Rect gameView = DebugLayout::GetGameViewRect(
		{ static_cast<float>(WinApp::kClientWidth), static_cast<float>(WinApp::kClientHeight) });
	dxCommon->SetViewportAndScissor(gameView.x, gameView.y, gameView.width, gameView.height);
#endif
	// 3Dゲーム画面を描いた後にHPと遷移用スプライトを重ねる。
	courseManager_->Draw();
	forestManager_->Draw();
	if (gameplayStarted_) {
		coursePatternManager_->Draw();
	}
	if (ghostObject_) {
		ghostObject_->Draw();
	}
	player_->Draw();
	// 3Dモデルの後ろではなく、UIの前にパーティクルを重ねる。
	ParticleManager::GetInstance()->Draw();

	ID3D12GraphicsCommandList* commandList = Object3dCommon::GetInstance()->GetDxCommon()->GetCommandList();
	SpriteCommon::GetInstance()->PreDraw(commandList);
	// オープニングから同じ夜色を重ね、操作開始時だけ急に暗くならないようにする。
	nightTintSprite_->Draw(commandList);
	if (gameplayStarted_) {
		for (int i = 0; i < player_->GetHp(); ++i) {
			hpSprites_[i]->Draw(commandList);
		}
	}
	if (startRunEffectActive_) {
		for (const auto& sprite : startRunSprites_) {
			sprite->Draw(commandList);
		}
	}
	if (sceneRevealActive_) {
		revealLeftSprite_->Draw(commandList);
		revealRightSprite_->Draw(commandList);
	}
	if (gameplayStarted_) {
		spiritGaugeBackSprite_->Draw(commandList);
		spiritGaugeFillSprite_->Draw(commandList);
		for (const auto& digit : scoreDigitSprites_) {
			digit->Draw(commandList);
		}
		returnTitleSprite_->Draw(commandList);
		const float remaining = PrototypeCourse::CurrentTurn().distance - courseManager_->GetRunDistance();
		if (!PrototypeCourse::IsTrialTurn(PrototypeCourse::CurrentTurn()) && remaining > 0.0f && remaining <= 35.0f) {
			for (const auto& cue : prototypeTurnCue_) { cue->Draw(commandList); }
		}
	}
	if (tutorialActive_) {
		tutorialSprite_->Draw(commandList);
	}
	if (gameOverPhase_ != GameOverPhase::None) {
		gameOverTintSprite_->Draw(commandList);
		for (const DeathHandStamp& stamp : deathHandStamps_) {
			stamp.sprite->Draw(commandList);
		}
		gameOverFadeSprite_->Draw(commandList);
	}
#ifdef USE_IMGUI
	// ImGui はウィンドウ全体へ描くので、描画前に通常の領域へ戻す。
	dxCommon->ResetViewportAndScissor();
#endif
}
