#pragma once

#include "BaseScene.h"
#include "Animation.h"
#include <vector>
#include <memory>
#include <cstdint>

class Camera;
class Object3dCommon;
class Object3d;
class Model;
class Sprite;
class Player;
class CourseManager;
class CoursePatternManager;
class ForestManager;

class GamePlayScene : public BaseScene {
public:
	GamePlayScene();
	~GamePlayScene() override;
	void Initialize() override;
	void Finalize() override;
	void Update() override;
	void Draw() override;

private:
	enum class GameOverPhase {
		None,
		Impact,
		Falling,
		Hold,
		HandCover,
		FadeOut,
	};

	struct DeathHandStamp {
		std::unique_ptr<Sprite> sprite;
		Math::Vector2 baseSize{};
		float appearTime = 0.0f;
	};

	void UpdateOpeningCamera();
	void UpdateGhost();
	void InitializeStartRunEffect();
	void UpdateStartRunEffect();
	void InitializeSceneReveal();
	void UpdateSceneReveal();
	void InitializeGameUi();
	void UpdateGameUi();
	void InitializeScoreUi();
	void UpdateScoreUi();
	void InitializeGameOverEffect();
	void StartGameOverSequence();
	void UpdateGameOverSequence();
	void UpdateDeathHands(float time);
	void UpdateGameplayParticles();
	void UpdateOpeningParticles();
	void DrawDebugToolbar();
	void ApplyGameplayCamera();
	float NextDeathHandRandom01();

	Object3dCommon* object3dCommon_ = nullptr;
	std::unique_ptr<Camera> camera_;
	std::unique_ptr<Player> player_;
	std::unique_ptr<Object3d> ghostObject_;
	std::unique_ptr<CourseManager> courseManager_;
	std::unique_ptr<CoursePatternManager> coursePatternManager_;
	std::unique_ptr<ForestManager> forestManager_;
	Model* animatedModel_ = nullptr;
	Model* ghostModel_ = nullptr;
	std::vector<std::unique_ptr<Sprite>> hpSprites_;
	std::vector<std::unique_ptr<Sprite>> startRunSprites_;
	std::vector<size_t> startRunAppearRanks_;
	std::unique_ptr<Sprite> revealLeftSprite_;
	std::unique_ptr<Sprite> revealRightSprite_;
	std::unique_ptr<Sprite> tutorialSprite_;
	std::unique_ptr<Sprite> spiritGaugeBackSprite_;
	std::unique_ptr<Sprite> spiritGaugeFillSprite_;
	std::unique_ptr<Sprite> nightTintSprite_;
	std::unique_ptr<Sprite> returnTitleSprite_;
	std::vector<std::unique_ptr<Sprite>> prototypeTurnCue_;
	std::vector<std::unique_ptr<Sprite>> scoreDigitSprites_;
	std::unique_ptr<Sprite> gameOverTintSprite_;
	std::unique_ptr<Sprite> gameOverFadeSprite_;
	std::vector<DeathHandStamp> deathHandStamps_;
	Animation animation_{};
	Animation jumpAnimation_{};
	Animation deathAnimation_{};
	Animation ghostAnimation_{};
	float animationTime_ = 0.0f;
	float jumpAnimationTime_ = 0.0f;
	bool wasJumping_ = false;
	float deathAnimationTime_ = 0.0f;
	float ghostAnimationTime_ = 0.0f;
	float openingCameraTime_ = 0.0f;
	float startRunFadeTime_ = 0.0f;
	float sceneRevealTime_ = 0.0f;
	float tutorialFadeTime_ = 0.0f;
	float playerDustEmitTime_ = 0.0f;
	float fogEmitTime_ = 0.0f;
	float openingFogTime_ = 0.0f;
	bool gameplayStarted_ = false;
	bool startRunEffectActive_ = true;
	bool sceneRevealActive_ = true;
	bool tutorialActive_ = true;
	bool debugPaused_ = false;
	Math::Vector3 gameplayCameraOffset_{ 0.0f, 4.0f, -10.0f };
	Math::Vector3 gameplayCameraRotation_{ 0.3f, 0.0f, 0.0f };
	bool prototypeTurnChecked_ = false;
	bool prototypeApproachChecked_ = false;
	int soulCollectedCount_ = 0;
	int score_ = 0;
	GameOverPhase gameOverPhase_ = GameOverPhase::None;
	float gameOverPhaseTime_ = 0.0f;
	uint32_t deathHandRandomState_ = 0x6D2B79F5u;
};
