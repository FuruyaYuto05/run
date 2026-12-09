#pragma once

#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <rapidjson/document.h>

// JSONの読み込みに失敗した場合も、以前の設定でゲームを開始できる。
struct SpawnPatternSettings {
	float weight;
	float advance;
	float obstacleOffset;
	float itemOffset;
	int itemCount;
	float itemSpacing;
};
struct GameSettings {
	float prototypeTurnDistance = 100.0f;
	float prototypeTurnMin = 100.0f;
	float prototypeTurnMax = 100.0f;
	float treeScale = 0.25f, treeSideMin = 3.803f, treeSideMax = 3.803f;
	float treeSpacingMin = 2.383f, treeSpacingMax = 15.0f;
	float villageStart = 300.0f, firstBuildingDistance = 20.898f;
	float buildingScale = 0.651f, buildingSideMin = 4.3f, buildingSideMax = 4.3f, buildingSpacing = 2.0f;
	float logSideX = 4.2f;
	float villageRopeChance = 0.25f;
	float platformMinInterval = 65.0f, platformMaxInterval = 100.0f;
	std::array<SpawnPatternSettings, 4> patterns{{
		{ 10, 11, 0, 2.0f, 2, 2.25f },
		{ 70, 14, 3.5f, 6.0f, 2, 2.25f },
		{ 7, 19, 3.5f, 6.2f, 5, 2.25f },
		{ 13, 15, 3.5f, 7.0f, 1, 2.25f },
	}};
};

inline bool LoadGameSettings(GameSettings& output, std::string& error) {
	constexpr const char* path = "resources/gameSettings.json";
	std::ifstream file(path, std::ios::binary);
	if (!file) { error = std::string("Cannot open ") + path; return false; }
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	rapidjson::Document doc;
	doc.Parse(text.c_str());
	if (doc.HasParseError() || !doc.IsObject()) { error = "Invalid JSON in " + std::string(path); return false; }
	GameSettings result;
	auto number = [&](const rapidjson::Value& object, const char* key, float& target, float low, float high) {
		if (!object.IsObject() || !object.HasMember(key) || !object[key].IsNumber()) { error = std::string("Missing or invalid: ") + key; return false; }
		const double value = object[key].GetDouble();
		if (!std::isfinite(value) || value < low || value > high) { error = std::string("Out of range: ") + key; return false; }
		target = static_cast<float>(value);
		return true;
	};
	// 直線・右折・直線の試作。古いlength指定も固定距離として読み込む。
	if (doc.HasMember("course")) {
		const auto& course = doc["course"];
		if (!course.IsObject() || !course.HasMember("segments") || !course["segments"].IsArray() || course["segments"].Size() != 3) { error = "course.segments must contain straight, right, straight"; return false; }
		const auto& segments = course["segments"];
		const char* types[] = { "straight", "right", "straight" };
		for (rapidjson::SizeType i = 0; i < 3; ++i) {
			if (!segments[i].IsObject() || !segments[i].HasMember("type") || !segments[i]["type"].IsString() || std::string(segments[i]["type"].GetString()) != types[i]) { error = "Invalid prototype course segment type"; return false; }
		}
		if (segments[0].HasMember("minLength") || segments[0].HasMember("maxLength")) {
			if (!number(segments[0], "minLength", result.prototypeTurnMin, 40.0f, 10000.0f) ||
				!number(segments[0], "maxLength", result.prototypeTurnMax, 40.0f, 10000.0f)) { return false; }
			if (result.prototypeTurnMin > result.prototypeTurnMax) { error = "course minLength exceeds maxLength"; return false; }
		} else {
			if (!number(segments[0], "length", result.prototypeTurnDistance, 30.0f, 10000.0f)) { return false; }
			result.prototypeTurnMin = result.prototypeTurnDistance;
			result.prototypeTurnMax = result.prototypeTurnDistance;
		}
	}
	if (!doc.HasMember("forest") || !doc["forest"].IsObject() || !doc.HasMember("spawn") || !doc["spawn"].IsObject()) { error = "Missing forest or spawn section"; return false; }
	const auto& forest = doc["forest"];
	if (!number(forest, "treeScale", result.treeScale, 0.01f, 10) ||
		!number(forest, "treeSideMin", result.treeSideMin, 0, 100) || !number(forest, "treeSideMax", result.treeSideMax, 0, 100) ||
		!number(forest, "treeSpacingMin", result.treeSpacingMin, 0.1f, 100) || !number(forest, "treeSpacingMax", result.treeSpacingMax, 0.1f, 100) ||
		!number(forest, "villageStart", result.villageStart, 0, 10000) || !number(forest, "firstBuildingDistance", result.firstBuildingDistance, 0, 1000) ||
		!number(forest, "buildingScale", result.buildingScale, 0.01f, 10) || !number(forest, "buildingSideMin", result.buildingSideMin, 0, 100) ||
		!number(forest, "buildingSideMax", result.buildingSideMax, 0, 100) || !number(forest, "buildingSpacing", result.buildingSpacing, 0.1f, 100)) { return false; }
	if (result.treeSideMin > result.treeSideMax || result.treeSpacingMin > result.treeSpacingMax || result.buildingSideMin > result.buildingSideMax) { error = "Forest minimum exceeds maximum"; return false; }
	const auto& spawn = doc["spawn"];
	if (!number(spawn, "logSideX", result.logSideX, 3.01f, 20)) { return false; }
	if (spawn.HasMember("villageRopeChance") &&
		!number(spawn, "villageRopeChance", result.villageRopeChance, 0.0f, 1.0f)) { return false; }
	if (spawn.HasMember("platformMinInterval") &&
		!number(spawn, "platformMinInterval", result.platformMinInterval, 30.0f, 1000.0f)) { return false; }
	if (spawn.HasMember("platformMaxInterval") &&
		!number(spawn, "platformMaxInterval", result.platformMaxInterval, 30.0f, 1000.0f)) { return false; }
	if (result.platformMinInterval > result.platformMaxInterval) { error = "Platform minimum interval exceeds maximum"; return false; }
	const char* names[] = { "soulPair", "lanternDetour", "logReward", "ofudaDetour" };
	float totalWeight = 0;
	for (size_t i = 0; i < result.patterns.size(); ++i) {
		if (!spawn.HasMember(names[i]) || !spawn[names[i]].IsObject()) { error = std::string("Missing spawn pattern: ") + names[i]; return false; }
		const auto& entry = spawn[names[i]];
		auto& pattern = result.patterns[i];
		if (!number(entry, "weight", pattern.weight, 0, 10000) || !number(entry, "advance", pattern.advance, 0.1f, 200) ||
			!number(entry, "obstacleOffset", pattern.obstacleOffset, 0, 200) || !number(entry, "itemOffset", pattern.itemOffset, 0, 200) ||
			!number(entry, "itemSpacing", pattern.itemSpacing, 0.1f, 100)) { error = std::string(names[i]) + ": " + error; return false; }
		if (!entry.HasMember("itemCount") || !entry["itemCount"].IsInt() || entry["itemCount"].GetInt() < 0 || entry["itemCount"].GetInt() > 20) { error = std::string(names[i]) + ": invalid itemCount"; return false; }
		pattern.itemCount = entry["itemCount"].GetInt();
		totalWeight += pattern.weight;
	}
	if (totalWeight <= 0) { error = "At least one spawn weight must be positive"; return false; }
	output = result;
	return true;
}
