#pragma once

#include <memory>
#include <vector>

class CourseSegment;
class Object3dCommon;
class Object3d;

class CourseManager {
public:
	CourseManager();
	~CourseManager();

	void Initialize(Object3dCommon* object3dCommon);
	void Finalize();
	void Update(float cameraZ, bool recycleSegments = true);
	void UpdateTransformOnly();
	void Draw();
	void DrawImGui();
	float GetMoveSpeed() const { return moveSpeed_; }
	float GetRunDistance() const { return runDistance_; }

private:
	std::vector<std::unique_ptr<CourseSegment>> courseSegments_;
	std::vector<std::unique_ptr<Object3d>> cornerFloors_;
	std::vector<std::unique_ptr<Object3d>> cornerForestGrounds_;
	float moveSpeed_ = 0.20f;
	float initialMoveSpeed_ = 0.20f;
	float comparisonElapsedTime_ = 0.0f;
	float runDistance_ = 0.0f;
	float villageStartDistance_ = 300.0f;
	size_t totalRecycleCount_ = 0;
};
