#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include "VanillaNifCalibration.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <limits>
#include <span>
#include <spdlog/sinks/basic_file_sink.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace
{
	using TrueConeShouts::Calibration::CurvePoint;
	using TrueConeShouts::Calibration::kVoiceFlameWaveProject03Curve;
	using TrueConeShouts::Calibration::kVoicePushProjectile03Curve;

	constexpr float kPi = 3.14159265358979323846f;

	struct Settings
	{
		bool enabled{ true };
		bool requirePlayerShooter{ false };
		bool requireVoicePower{ true };
		bool patchRuntimeCollision{ true };
		bool patchVisuals{ true };
		bool useVanillaNifCalibrations{ true };
		bool useV12VisualPath{ true };
		bool dumpSceneTree{};
		bool densityCompensation{ true };
		float visualScale{ 4.0f };
		bool distanceVisualScale{ true };
		float visualRootZOffset{ 120.0f };
		float densityGain{ 2.2f };
		std::string densityExcludedTokens{ "Cyclone,BendWill" };
		float targetConeDegrees{ 15.0f };
		float minimumInitialCollisionRadius{ 32.0f };
		bool logMatches{};
	};

	struct ProjectilePatchInfo
	{
		float originalConeSpread;
		float originalConeTangent;
		float originalInitialCollisionRadius;
		float targetConeSpread;
		float targetConeTangent;
		float targetInitialCollisionRadius;
		std::string editorID;
		std::string modelPath;
	};

	struct GeometryWorldScaleState
	{
		float baseline{ 1.0f };
		float lastApplied{ 1.0f };
		bool hasLastApplied{};
	};

	struct BaselineTransform
	{
		RE::NiPoint3 translate;
		float scale{ 1.0f };
	};

	struct VisualProjectileState
	{
		std::uintptr_t root{};
		std::uint64_t lastTouched{};
		float lastDistance{ -1.0f };
		float originalRootToProjectileZ{};
		bool hasOriginalRootToProjectileZ{};
		float lastLoggedVisualScale{ -1.0f };
		std::uint8_t loggedPhaseMask{};
		std::unordered_map<std::uintptr_t, GeometryWorldScaleState> geometries;
		std::unordered_map<std::uintptr_t, BaselineTransform> v12Baselines;
	};

	struct GeometryMetrics
	{
		std::uint32_t count{};
		float minWorldScale{ std::numeric_limits<float>::max() };
		float maxWorldScale{};
		float maxWorldBoundRadius{};
	};

	struct VisualScaleResult
	{
		float scale{ 1.0f };
		float originalRadius{};
		float targetRadius{};
		float measuredHalfWidth{};
		float collisionEnvelopeScale{ 1.0f };
		float distanceEnvelopeScale{ 1.0f };
		float calibrationWeight{};
		std::string_view mode{ "relative-envelope-fallback" };
	};

	enum class DensityTarget : std::uint8_t
	{
		kMaterialAlpha,
		kEffectBaseColorScale,
		kLightingEmissiveMult
	};

	struct DensityShaderState
	{
		DensityTarget target{ DensityTarget::kMaterialAlpha };
		std::uintptr_t material{};
		std::uint64_t lastTouched{};
		float baseline{ 1.0f };
		float lastApplied{ 1.0f };
		bool hasLastApplied{};
		bool logged{};
	};

	struct DensityMetrics
	{
		std::uint32_t opacityTargets{};
		std::uint32_t additiveTargets{};
		float minBefore{ std::numeric_limits<float>::max() };
		float maxBefore{};
		float minAfter{ std::numeric_limits<float>::max() };
		float maxAfter{};
	};

	constexpr std::size_t kMaxTrackedVisualProjectiles = 256;
	constexpr std::size_t kMaxTrackedDensityShaders = 4096;

	Settings g_settings;
	std::uint64_t g_visualStateClock{};
	std::uint64_t g_densityStateClock{};
	std::unordered_map<std::uintptr_t, VisualProjectileState> g_visualStates;
	std::unordered_map<std::uintptr_t, DensityShaderState> g_densityShaderStates;
	std::unordered_map<std::uint32_t, ProjectilePatchInfo> g_projectilePatches;
	std::unordered_set<std::uint32_t> g_loggedRejectedProjectiles;
	std::unordered_set<std::string> g_loggedSceneTreeModels;
	std::unordered_set<std::string> g_loggedDensityExclusions;
	std::unordered_set<std::string> g_loggedSoulTearVisualModes;
	bool g_hooksInstalled{};
	bool g_updateHookObserved{};
	bool g_3DLoadedHookObserved{};

	[[nodiscard]] float DegToRad(float a_degrees)
	{
		return a_degrees * kPi / 180.0f;
	}

	[[nodiscard]] float HalfAngleTan(float a_degrees)
	{
		return std::tan(DegToRad(a_degrees * 0.5f));
	}

	[[nodiscard]] float FullAngleTan(float a_degrees)
	{
		return std::tan(DegToRad(a_degrees));
	}

	[[nodiscard]] float AbsDiff(float a_lhs, float a_rhs)
	{
		return std::abs(a_lhs - a_rhs);
	}

	[[nodiscard]] float TargetConeTangent(float a_runtimeTangent, float a_originalConeDegrees, float a_targetConeDegrees)
	{
		const auto target = std::max(a_originalConeDegrees, a_targetConeDegrees);
		if (target <= 0.0f) {
			return std::max(0.0f, a_runtimeTangent);
		}

		if (a_originalConeDegrees <= 0.0f || a_runtimeTangent <= 0.0f) {
			return FullAngleTan(target);
		}

		const auto sourceHalf = HalfAngleTan(a_originalConeDegrees);
		const auto sourceFull = FullAngleTan(a_originalConeDegrees);
		const auto looksLikeFullAngle = AbsDiff(a_runtimeTangent, sourceFull) < AbsDiff(a_runtimeTangent, sourceHalf);

		const auto sourceConvention = looksLikeFullAngle ? sourceFull : sourceHalf;
		const auto targetConvention = looksLikeFullAngle ? FullAngleTan(target) : HalfAngleTan(target);
		if (sourceConvention <= 0.0f) {
			return targetConvention;
		}

		return a_runtimeTangent * (targetConvention / sourceConvention);
	}

	[[nodiscard]] std::string Trim(std::string_view a_text)
	{
		const auto first = a_text.find_first_not_of(" \t\r\n");
		if (first == std::string_view::npos) {
			return {};
		}

		const auto last = a_text.find_last_not_of(" \t\r\n");
		return std::string(a_text.substr(first, last - first + 1));
	}

	[[nodiscard]] bool ParseBool(std::string_view a_value, bool a_default)
	{
		auto value = Trim(a_value);
		std::ranges::transform(value, value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (value == "true" || value == "1" || value == "yes" || value == "on") {
			return true;
		}
		if (value == "false" || value == "0" || value == "no" || value == "off") {
			return false;
		}
		return a_default;
	}

	[[nodiscard]] float ParseFloat(std::string_view a_value, float a_default)
	{
		const auto value = Trim(a_value);
		float parsed = a_default;
		const auto* first = value.data();
		const auto* last = first + value.size();
		const auto result = std::from_chars(first, last, parsed);
		return result.ec == std::errc{} ? parsed : a_default;
	}

	void LoadSettings()
	{
		const auto path = std::filesystem::current_path() / "Data" / "SKSE" / "Plugins" / "ConeShoutRuntimeVisuals.ini";
		std::ifstream input(path);
		if (!input) {
			SKSE::log::info("ConeShoutRuntimeVisuals.ini not found, using defaults");
			return;
		}

		std::string section;
		std::string line;
		bool legacyAbsoluteVisualConfigDetected = false;
		bool withdrawnNifControllerConfigDetected = false;
		while (std::getline(input, line)) {
			auto clean = Trim(line);
			if (clean.empty() || clean.starts_with(';') || clean.starts_with('#')) {
				continue;
			}

			if (clean.starts_with('[') && clean.ends_with(']')) {
				section = clean.substr(1, clean.size() - 2);
				continue;
			}

			const auto equals = clean.find('=');
			if (equals == std::string::npos) {
				continue;
			}

			const auto key = Trim(std::string_view(clean).substr(0, equals));
			const auto value = Trim(std::string_view(clean).substr(equals + 1));

			if (section == "General") {
				if (key == "Enabled") {
					g_settings.enabled = ParseBool(value, g_settings.enabled);
				} else if (key == "RequirePlayerShooter") {
					g_settings.requirePlayerShooter = ParseBool(value, g_settings.requirePlayerShooter);
				} else if (key == "RequireVoicePower") {
					g_settings.requireVoicePower = ParseBool(value, g_settings.requireVoicePower);
				} else if (key == "PatchRuntimeCollision") {
					g_settings.patchRuntimeCollision = ParseBool(value, g_settings.patchRuntimeCollision);
				} else if (key == "PatchVisuals") {
					g_settings.patchVisuals = ParseBool(value, g_settings.patchVisuals);
				} else if (key == "UseVanillaNifCalibrations") {
					g_settings.useVanillaNifCalibrations = ParseBool(value, g_settings.useVanillaNifCalibrations);
				} else if (key == "VisualScale" || key == "DiagnosticFixedVisualScale") {
					g_settings.visualScale = ParseFloat(value, g_settings.visualScale);
				} else if (key == "DistanceVisualScale") {
					g_settings.distanceVisualScale = ParseBool(value, g_settings.distanceVisualScale);
				} else if (key == "VisualRootZOffset") {
					g_settings.visualRootZOffset = ParseFloat(value, g_settings.visualRootZOffset);
				} else if (key == "DensityCompensation" || key == "DiagnosticDensityCompensation") {
					g_settings.densityCompensation = ParseBool(value, g_settings.densityCompensation);
				} else if (key == "DensityGain" || key == "DiagnosticDensityGain") {
					g_settings.densityGain = ParseFloat(value, g_settings.densityGain);
				} else if (key == "DensityExcludedTokens" || key == "DiagnosticDensityExcludedTokens") {
					g_settings.densityExcludedTokens = value;
				} else if (key == "DumpSceneTree" || key == "DiagnosticDumpSceneTree") {
					g_settings.dumpSceneTree = ParseBool(value, g_settings.dumpSceneTree);
				} else if (key == "DiagnosticUseV12FixedScale") {
					// Retained as a harmless compatibility key. The verified v1.2 visual
					// path remains the production transform path in True Cone Shouts 1.3.1.
				} else if (key == "ScaleVisibleBranches") {
					// Ignored legacy traversal setting.
				} else if (key == "ScaleAllVisualNodes") {
					// Ignored legacy traversal setting.
				} else if (key == "UseNifControllerScale") {
					withdrawnNifControllerConfigDetected =
						withdrawnNifControllerConfigDetected || ParseBool(value, false);
				} else if (key == "UseProjectileRuntimeScale") {
					// Ignored legacy runtime-scale setting.
				} else if (key == "ScaleRootVisualNode") {
					// Ignored legacy root-only path.
				} else if (key == "ScaleCoreVisualNodes" || key == "ScaleCoreVisualNodesWhenRootScaled") {
					// Ignored legacy core-node path.
				} else if (key == "UseAbsoluteVisualConeScaling" || key == "VisualReferenceRadius") {
					legacyAbsoluteVisualConfigDetected = true;
				} else if (key == "TargetConeDegrees") {
					g_settings.targetConeDegrees = ParseFloat(value, g_settings.targetConeDegrees);
				} else if (key == "MinimumInitialCollisionRadius") {
					g_settings.minimumInitialCollisionRadius = ParseFloat(value, g_settings.minimumInitialCollisionRadius);
				} else if (key == "MaxVisualScale") {
					// Ignored legacy key. VisualScale is clamped to the supported range.
				} else if (key == "CoreVisualScaleFactor") {
					// Ignored legacy core-node tuning.
				} else if (key == "MaxCoreVisualScale") {
					// Ignored legacy core-node tuning.
				} else if (key == "ApplyNodeScale") {
					// Withdrawn local-transform setting.
				} else if (key == "ApplyNodeTranslation") {
					// Ignored legacy translation setting.
				} else if (key == "LogMatches") {
					g_settings.logMatches = ParseBool(value, g_settings.logMatches);
				}
			}
		}

		if (legacyAbsoluteVisualConfigDetected) {
			SKSE::log::warn(
				"Detected obsolete absolute-visual settings; True Cone Shouts 1.3.1 ignores them and uses the verified v1.2 local-transform path.");
		}

		// A withdrawn experimental NiTimeController attachment could create a cyclic
		// controller list and freeze the game as soon as a shout effect loaded. Never
		// allow a stale INI to re-enable that path.
		if (withdrawnNifControllerConfigDetected) {
			SKSE::log::critical(
				"UseNifControllerScale=true was requested by the INI, but this withdrawn feature is forcibly disabled to prevent a controller-chain freeze.");
		}

		g_settings.visualScale = std::clamp(g_settings.visualScale, 1.0f, 8.0f);
		g_settings.densityGain = std::clamp(g_settings.densityGain, 1.0f, 4.0f);
		const auto visualMode = g_settings.useV12VisualPath ?
		                          (g_settings.distanceVisualScale ?
			                          "v1.2-local-fixed-plus-v1.4.7-distance-envelope" :
			                          "v1.2-local-fixed-scale") :
		                          "post-update-geometry-world-scale";

		SKSE::log::info(
			"ConeShoutRuntimeVisuals settings: enabled={}, requirePlayerShooter={}, requireVoicePower={}, targetCone={}, minimumInitialCollisionRadius={}, patchRuntimeCollision={}, patchVisuals={}, visualMode={}, visualScale={}, distanceVisualScale={}, visualRootZOffset={}, dumpSceneTree={}, densityCompensation={}, densityGain={}, densityExcludedTokens={}, vanillaCalibrations={}, branchTranslation={}, visualUpperClamp={}",
			g_settings.enabled,
			g_settings.requirePlayerShooter,
			g_settings.requireVoicePower,
			g_settings.targetConeDegrees,
			g_settings.minimumInitialCollisionRadius,
			g_settings.patchRuntimeCollision,
			g_settings.patchVisuals,
			visualMode,
			g_settings.visualScale,
			g_settings.distanceVisualScale,
			g_settings.visualRootZOffset,
			g_settings.dumpSceneTree,
			g_settings.densityCompensation,
			g_settings.densityGain,
			g_settings.densityExcludedTokens,
			g_settings.useVanillaNifCalibrations,
			g_settings.useV12VisualPath,
			g_settings.useV12VisualPath && !g_settings.distanceVisualScale ? "8" : "none");
	}

	[[nodiscard]] bool IsShoutConeProjectile(RE::ConeProjectile* a_projectile)
	{
		if (!a_projectile) {
			return false;
		}

		const auto& runtimeData = a_projectile->GetProjectileRuntimeData();

		if (g_settings.requireVoicePower) {
			const auto* spell = runtimeData.spell;
			if (!spell || spell->GetSpellType() != RE::MagicSystem::SpellType::kVoicePower) {
				return false;
			}
		}

		if (g_settings.requirePlayerShooter) {
			const auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				return false;
			}

			const auto shooter = runtimeData.shooter.get();
			if (shooter.get() != player) {
				return false;
			}
		}

		return true;
	}

	[[nodiscard]] bool StartsWith(std::string_view a_value, std::string_view a_prefix)
	{
		return a_value.size() >= a_prefix.size() && a_value.substr(0, a_prefix.size()) == a_prefix;
	}

	[[nodiscard]] bool ContainsAsciiInsensitive(std::string_view a_value, std::string_view a_needle)
	{
		if (a_needle.empty() || a_needle.size() > a_value.size()) {
			return false;
		}

		const auto equalsInsensitive = [](char a_lhs, char a_rhs) {
			return std::tolower(static_cast<unsigned char>(a_lhs)) ==
			       std::tolower(static_cast<unsigned char>(a_rhs));
		};
		return std::search(a_value.begin(), a_value.end(), a_needle.begin(), a_needle.end(), equalsInsensitive) != a_value.end();
	}

	[[nodiscard]] bool IsSoulTearProjectile(
		RE::ConeProjectile* a_projectile,
		const ProjectilePatchInfo& a_info)
	{
		std::string_view spellEditorID;
		if (a_projectile) {
			const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
			if (const auto* spell = runtimeData.spell) {
				if (const auto* editorID = spell->GetFormEditorID()) {
					spellEditorID = editorID;
				}
			}
		}

		const std::array<std::string_view, 3> fields{
			a_info.editorID,
			a_info.modelPath,
			spellEditorID
		};
		for (const auto field : fields) {
			if (ContainsAsciiInsensitive(field, "SoulTear") ||
			    ContainsAsciiInsensitive(field, "SoulRend")) {
				return true;
			}
		}

		return false;
	}

	struct DensityExclusionResult
	{
		bool excluded{};
		std::string token;
		std::string spellEditorID;
	};

	[[nodiscard]] DensityExclusionResult GetDensityExclusion(
		RE::ConeProjectile* a_projectile,
		const ProjectilePatchInfo& a_info)
	{
		DensityExclusionResult result;
		if (!a_projectile || g_settings.densityExcludedTokens.empty()) {
			return result;
		}

		const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		if (const auto* spell = runtimeData.spell) {
			if (const auto* editorID = spell->GetFormEditorID()) {
				result.spellEditorID = editorID;
			}
		}

		const std::array<std::string_view, 3> fields{
			a_info.editorID,
			a_info.modelPath,
			result.spellEditorID
		};
		const std::string_view tokens{ g_settings.densityExcludedTokens };
		std::size_t start{};
		while (start <= tokens.size()) {
			const auto end = tokens.find_first_of(",;|", start);
			const auto token = Trim(tokens.substr(start, end == std::string_view::npos ? tokens.size() - start : end - start));
			if (!token.empty()) {
				for (const auto field : fields) {
					if (ContainsAsciiInsensitive(field, token)) {
						result.excluded = true;
						result.token = token;
						return result;
					}
				}
			}
			if (end == std::string_view::npos) {
				break;
			}
			start = end + 1;
		}

		return result;
	}

	[[nodiscard]] const char* GetRTTIName(const RE::NiObject* a_object)
	{
		const auto* rtti = a_object ? a_object->GetRTTI() : nullptr;
		const auto* name = rtti ? rtti->GetName() : nullptr;
		return name && name[0] != '\0' ? name : "<unknown-rtti>";
	}

	[[nodiscard]] const char* GetObjectName(const RE::NiObjectNET* a_object)
	{
		const auto* name = a_object ? a_object->name.c_str() : nullptr;
		return name && name[0] != '\0' ? name : "<unnamed>";
	}

	[[nodiscard]] bool IsV12CoreVisualNode(const RE::NiAVObject* a_object)
	{
		if (!a_object) {
			return false;
		}

		const std::string_view name{ GetObjectName(a_object) };
		return StartsWith(name, "GeoSphere") ||
		       StartsWith(name, "HandObject") ||
		       StartsWith(name, "Cylinder") ||
		       StartsWith(name, "Gravity") ||
		       StartsWith(name, "StripParticleMover") ||
		       StartsWith(name, "PArray") ||
		       StartsWith(name, "PBomb");
	}

	[[nodiscard]] float ComputeV12CoreVisualScale(float a_visualScale)
	{
		constexpr float factor = 0.35f;
		constexpr float maxScale = 2.5f;
		const auto unclamped = 1.0f + (std::max(1.0f, a_visualScale) - 1.0f) * factor;
		return std::clamp(unclamped, 1.0f, maxScale);
	}

	std::uint32_t CaptureAndScaleV12Default(
		RE::NiAVObject* a_object,
		std::unordered_map<std::uintptr_t, BaselineTransform>& a_baselines,
		float a_scale,
		bool a_isRoot,
		bool a_rootScaled,
		bool a_coreScaledAncestor,
		bool a_scaleCoreNodes)
	{
		if (!a_object) {
			return 0;
		}

		const auto key = reinterpret_cast<std::uintptr_t>(a_object);
		const auto [it, inserted] = a_baselines.try_emplace(
			key,
			BaselineTransform{
				a_object->local.translate,
				a_object->local.scale,
			});
		(void)inserted;

		// This intentionally reproduces the default v1.2 scene-graph path. The
		// root receives the full fixed multiplier; the first matching core node in
		// each branch receives v1.2's limited extra scale and X/Z translation.
		const auto scaleThisRoot = a_isRoot;
		const auto scaleThisCoreChild = a_scaleCoreNodes &&
		                                !a_isRoot &&
		                                a_rootScaled &&
		                                !a_coreScaledAncestor &&
		                                IsV12CoreVisualNode(a_object);
		const auto objectScale = scaleThisCoreChild ? ComputeV12CoreVisualScale(a_scale) : a_scale;

		std::uint32_t count{};
		if (scaleThisRoot || scaleThisCoreChild) {
			auto& local = a_object->local;
			if (!a_isRoot) {
				local.translate.x = it->second.translate.x * objectScale;
				local.translate.z = it->second.translate.z * objectScale;
				local.translate.y = it->second.translate.y;
			}
			local.scale = it->second.scale * objectScale;
			++count;
		}

		if (auto* node = a_object->AsNode()) {
			const auto rootScaled = a_rootScaled || scaleThisRoot;
			const auto coreScaledAncestor = a_coreScaledAncestor || scaleThisCoreChild;
			for (auto& childPtr : node->GetChildren()) {
				count += CaptureAndScaleV12Default(
					childPtr.get(),
					a_baselines,
					a_scale,
					false,
					rootScaled,
					coreScaledAncestor,
					a_scaleCoreNodes);
			}
		}

		return count;
	}

	struct GeometryBlendInfo
	{
		bool known{};
		bool additive{};
		std::int32_t source{ -1 };
		std::int32_t destination{ -1 };
	};

	[[nodiscard]] RE::BSShaderProperty* GetShaderProperty(RE::BSGeometry* a_geometry)
	{
		if (!a_geometry) {
			return nullptr;
		}

		auto& runtimeData = a_geometry->GetGeometryRuntimeData();
		return runtimeData.shaderProperty.get();
	}

	[[nodiscard]] GeometryBlendInfo GetGeometryBlendInfo(
		RE::BSGeometry* a_geometry,
		const RE::BSShaderProperty* a_shader)
	{
		GeometryBlendInfo result;
		if (a_geometry) {
			auto& runtimeData = a_geometry->GetGeometryRuntimeData();
			if (auto* alpha = runtimeData.alphaProperty.get(); alpha && alpha->GetAlphaBlending()) {
				const auto source = alpha->GetSrcBlendMode();
				const auto destination = alpha->GetDestBlendMode();
				result.known = true;
				result.source = static_cast<std::int32_t>(source);
				result.destination = static_cast<std::int32_t>(destination);
				result.additive = destination == RE::NiAlphaProperty::AlphaFunction::kOne &&
				                  source != RE::NiAlphaProperty::AlphaFunction::kZero;
				return result;
			}
		}

		if (a_shader && a_shader->effectData) {
			const auto source = a_shader->effectData->srcBlend;
			const auto destination = a_shader->effectData->destBlend;
			result.known = true;
			result.source = static_cast<std::int32_t>(source);
			result.destination = static_cast<std::int32_t>(destination);
			result.additive = destination == RE::NiAlphaProperty::AlphaFunction::kOne &&
			                  source != RE::NiAlphaProperty::AlphaFunction::kZero;
		}
		return result;
	}

	[[nodiscard]] const char* DensityTargetName(DensityTarget a_target)
	{
		switch (a_target) {
		case DensityTarget::kEffectBaseColorScale:
			return "effect-base-color-scale";
		case DensityTarget::kLightingEmissiveMult:
			return "lighting-emissive-mult";
		default:
			return "material-alpha";
		}
	}

	[[nodiscard]] DensityTarget SelectDensityTarget(
		RE::BSShaderProperty* a_shader,
		const GeometryBlendInfo& a_blend)
	{
		if (a_blend.additive && a_shader) {
			if (a_shader->material && a_shader->GetMaterialType() == RE::BSShaderMaterial::Type::kEffect) {
				return DensityTarget::kEffectBaseColorScale;
			}
			if (netimmerse_cast<RE::BSLightingShaderProperty*>(a_shader)) {
				return DensityTarget::kLightingEmissiveMult;
			}
		}
		return DensityTarget::kMaterialAlpha;
	}

	[[nodiscard]] bool ReadDensityValue(
		RE::BSShaderProperty* a_shader,
		DensityTarget a_target,
		float& a_value,
		std::uintptr_t& a_material)
	{
		if (!a_shader) {
			return false;
		}

		a_material = reinterpret_cast<std::uintptr_t>(a_shader->material);
		switch (a_target) {
		case DensityTarget::kEffectBaseColorScale:
			if (a_shader->material && a_shader->GetMaterialType() == RE::BSShaderMaterial::Type::kEffect) {
				a_value = static_cast<RE::BSEffectShaderMaterial*>(a_shader->material)->baseColorScale;
				return std::isfinite(a_value);
			}
			return false;
		case DensityTarget::kLightingEmissiveMult:
			if (auto* lighting = netimmerse_cast<RE::BSLightingShaderProperty*>(a_shader)) {
				a_value = lighting->emissiveMult;
				return std::isfinite(a_value);
			}
			return false;
		default:
			a_value = a_shader->QMaterialAlpha();
			return std::isfinite(a_value);
		}
	}

	void WriteDensityValue(RE::BSShaderProperty* a_shader, DensityTarget a_target, float a_value)
	{
		if (!a_shader || !std::isfinite(a_value)) {
			return;
		}

		switch (a_target) {
		case DensityTarget::kEffectBaseColorScale:
			if (a_shader->material && a_shader->GetMaterialType() == RE::BSShaderMaterial::Type::kEffect) {
				static_cast<RE::BSEffectShaderMaterial*>(a_shader->material)->baseColorScale = a_value;
			}
			break;
		case DensityTarget::kLightingEmissiveMult:
			if (auto* lighting = netimmerse_cast<RE::BSLightingShaderProperty*>(a_shader)) {
				lighting->emissiveMult = a_value;
			}
			break;
		default:
			a_shader->SetMaterialAlpha(a_value);
			break;
		}
	}

	[[nodiscard]] float ComputeDensityValue(float a_baseline, DensityTarget a_target, float a_gain)
	{
		if (a_target == DensityTarget::kMaterialAlpha) {
			const auto alpha = std::clamp(a_baseline, 0.0f, 1.0f);
			return 1.0f - std::pow(1.0f - alpha, a_gain);
		}

		const auto intensity = std::max(0.0f, a_baseline);
		const auto safetyLimit = std::max(intensity, 64.0f);
		return std::min(intensity * a_gain, safetyLimit);
	}

	void ApplyDensityToShader(
		RE::BSShaderProperty* a_shader,
		const GeometryBlendInfo& a_blend,
		float a_gain,
		DensityMetrics& a_metrics)
	{
		if (!a_shader) {
			return;
		}

		const auto target = SelectDensityTarget(a_shader, a_blend);
		float current{};
		std::uintptr_t material{};
		if (!ReadDensityValue(a_shader, target, current, material)) {
			return;
		}

		const auto shaderKey = reinterpret_cast<std::uintptr_t>(a_shader);
		const auto ownerKey = target == DensityTarget::kLightingEmissiveMult || material == 0 ? shaderKey : material;
		const auto stateKey = ownerKey | static_cast<std::uintptr_t>(target);
		if (!g_densityShaderStates.contains(stateKey) && g_densityShaderStates.size() >= kMaxTrackedDensityShaders) {
			SKSE::log::warn("DENSITY state limit reached; skipping shader={:X}, owner={:X}", shaderKey, ownerKey);
			return;
		}

		// Material instances can be shared by more than one shader property. Key
		// material-backed adjustments by material address so the gain is applied
		// once rather than compounded by each referring geometry.
		auto& state = g_densityShaderStates[stateKey];
		state.lastTouched = ++g_densityStateClock;
		if (!state.hasLastApplied || state.target != target || state.material != material) {
			state.target = target;
			state.material = material;
			state.baseline = current;
			state.hasLastApplied = false;
			state.logged = false;
		} else if (std::abs(current - state.lastApplied) > 1.0e-4f) {
			// A native controller produced a fresh value this frame. Preserve that
			// authored animation as the new input instead of accumulating our gain.
			state.baseline = current;
		}

		const auto applied = ComputeDensityValue(state.baseline, target, a_gain);
		WriteDensityValue(a_shader, target, applied);
		state.lastApplied = applied;
		state.hasLastApplied = true;

		if (target == DensityTarget::kMaterialAlpha) {
			++a_metrics.opacityTargets;
		} else {
			++a_metrics.additiveTargets;
		}
		a_metrics.minBefore = std::min(a_metrics.minBefore, state.baseline);
		a_metrics.maxBefore = std::max(a_metrics.maxBefore, state.baseline);
		a_metrics.minAfter = std::min(a_metrics.minAfter, applied);
		a_metrics.maxAfter = std::max(a_metrics.maxAfter, applied);

		if (!state.logged && g_settings.logMatches) {
			SKSE::log::info(
				"DENSITY shader: address={:X}, stateOwner={:X}, type={}, target={}, blendKnown={}, srcBlend={}, destBlend={}, gain={}, baseline={}, applied={}, material={:X}",
				shaderKey,
				ownerKey,
				GetRTTIName(a_shader),
				DensityTargetName(target),
				a_blend.known,
				a_blend.source,
				a_blend.destination,
				a_gain,
				state.baseline,
				applied,
				material);
			state.logged = true;
		}
	}

	void ApplyVfxDensityCompensation(
		RE::NiAVObject* a_object,
		float a_gain,
		DensityMetrics& a_metrics,
		std::unordered_set<std::uintptr_t>& a_visitedShaders)
	{
		if (!a_object) {
			return;
		}

		if (auto* geometry = a_object->AsGeometry()) {
			if (auto* shader = GetShaderProperty(geometry)) {
				const auto key = reinterpret_cast<std::uintptr_t>(shader);
				if (a_visitedShaders.insert(key).second) {
					ApplyDensityToShader(shader, GetGeometryBlendInfo(geometry, shader), a_gain, a_metrics);
				}
			}
		}

		if (auto* node = a_object->AsNode()) {
			for (auto& childPtr : node->GetChildren()) {
				ApplyVfxDensityCompensation(childPtr.get(), a_gain, a_metrics, a_visitedShaders);
			}
		}
	}

	void LogControllerChain(const RE::NiObjectNET* a_owner, std::string_view a_path, std::string_view a_role)
	{
		constexpr std::uint32_t maxControllers = 64;
		std::unordered_set<std::uintptr_t> visited;
		std::uint32_t index{};
		for (auto* controller = a_owner ? a_owner->GetControllers() : nullptr;
		     controller && index < maxControllers;
		     controller = controller->GetNext(), ++index) {
			const auto key = reinterpret_cast<std::uintptr_t>(controller);
			if (!visited.insert(key).second) {
				SKSE::log::warn(
					"SCENE controller-cycle: path={}, role={}, index={}, address={:X}",
					a_path,
					a_role,
					index,
					key);
				return;
			}

			SKSE::log::info(
				"SCENE controller: path={}, role={}, index={}, type={}, flags={}, frequency={}, phase={}, keyTime=[{},{}], target={:X}, next={:X}",
				a_path,
				a_role,
				index,
				GetRTTIName(controller),
				controller->flags.underlying(),
				controller->frequency,
				controller->phase,
				controller->loKeyTime,
				controller->hiKeyTime,
				reinterpret_cast<std::uintptr_t>(controller->target),
				reinterpret_cast<std::uintptr_t>(controller->GetNext()));
		}

		if (index == maxControllers) {
			SKSE::log::warn("SCENE controller-limit: path={}, role={}, limit={}", a_path, a_role, maxControllers);
		}
	}

	void LogSceneObject(
		RE::NiAVObject* a_object,
		const std::string& a_parentPath,
		std::uint32_t a_childIndex,
		std::uint32_t a_depth,
		std::uint32_t& a_objectCount,
		std::unordered_set<std::uintptr_t>& a_visited)
	{
		constexpr std::uint32_t maxObjects = 512;
		if (!a_object || a_objectCount >= maxObjects) {
			return;
		}

		const auto key = reinterpret_cast<std::uintptr_t>(a_object);
		if (!a_visited.insert(key).second) {
			SKSE::log::warn("SCENE object-cycle: parentPath={}, childIndex={}, address={:X}", a_parentPath, a_childIndex, key);
			return;
		}

		++a_objectCount;
		const auto path = a_parentPath.empty() ?
		                    std::string(GetObjectName(a_object)) + "[0]" :
		                    a_parentPath + "/" + GetObjectName(a_object) + "[" + std::to_string(a_childIndex) + "]";
		auto* geometry = a_object->AsGeometry();
		SKSE::log::info(
			"SCENE object: depth={}, path={}, type={}, address={:X}, parent={:X}, localT=[{},{},{}], localScale={}, worldT=[{},{},{}], worldScale={}, previousWorldScale={}, boundCenter=[{},{},{}], boundRadius={}, isNode={}, isGeometry={}",
			a_depth,
			path,
			GetRTTIName(a_object),
			key,
			reinterpret_cast<std::uintptr_t>(a_object->parent),
			a_object->local.translate.x,
			a_object->local.translate.y,
			a_object->local.translate.z,
			a_object->local.scale,
			a_object->world.translate.x,
			a_object->world.translate.y,
			a_object->world.translate.z,
			a_object->world.scale,
			a_object->previousWorld.scale,
			a_object->worldBound.center.x,
			a_object->worldBound.center.y,
			a_object->worldBound.center.z,
			a_object->worldBound.radius,
			a_object->AsNode() != nullptr,
			geometry != nullptr);

		LogControllerChain(a_object, path, "object");

		if (geometry) {
			const auto& runtimeData = geometry->GetGeometryRuntimeData();
			SKSE::log::info(
				"SCENE geometry: path={}, geometryType={}, rendererData={:X}, skinInstance={:X}",
				path,
				geometry->GetType().underlying(),
				reinterpret_cast<std::uintptr_t>(runtimeData.rendererData),
				reinterpret_cast<std::uintptr_t>(runtimeData.skinInstance.get()));

			const std::array<RE::NiProperty*, 2> properties{
				runtimeData.alphaProperty.get(),
				runtimeData.shaderProperty.get()
			};
			for (std::uint32_t propertyIndex = 0; propertyIndex < properties.size(); ++propertyIndex) {
				auto* property = properties[propertyIndex];
				if (!property) {
					continue;
				}

				auto* shader = netimmerse_cast<RE::BSShaderProperty*>(property);
				auto* alphaProperty = netimmerse_cast<RE::NiAlphaProperty*>(property);
				const auto blend = GetGeometryBlendInfo(geometry, shader);
				float effectBaseColorScale = -1.0f;
				float lightingEmissiveMult = -1.0f;
				if (shader && shader->material && shader->GetMaterialType() == RE::BSShaderMaterial::Type::kEffect) {
					effectBaseColorScale = static_cast<RE::BSEffectShaderMaterial*>(shader->material)->baseColorScale;
				}
				if (auto* lighting = shader ? netimmerse_cast<RE::BSLightingShaderProperty*>(shader) : nullptr) {
					lightingEmissiveMult = lighting->emissiveMult;
				}
				SKSE::log::info(
					"SCENE property: path={}, slot={}, type={}, address={:X}, shaderMaterialType={}, shaderAlpha={}, materialAlpha={}, effectBaseColorScale={}, lightingEmissiveMult={}, alphaBlending={}, srcBlend={}, destBlend={}, additive={}",
					path,
					propertyIndex,
					GetRTTIName(property),
					reinterpret_cast<std::uintptr_t>(property),
					shader ? static_cast<std::int32_t>(shader->GetMaterialType()) : -1,
					shader ? shader->alpha : -1.0f,
					shader ? shader->QMaterialAlpha() : -1.0f,
					effectBaseColorScale,
					lightingEmissiveMult,
					alphaProperty ? alphaProperty->GetAlphaBlending() : false,
					blend.source,
					blend.destination,
					blend.additive);
				LogControllerChain(property, path, propertyIndex == 0 ? "property-0" : "property-1");
			}
		}

		if (auto* node = a_object->AsNode()) {
			std::uint32_t childIndex{};
			for (auto& childPtr : node->GetChildren()) {
				LogSceneObject(childPtr.get(), path, childIndex, a_depth + 1, a_objectCount, a_visited);
				++childIndex;
			}
		}
	}

	void DumpSceneTreeOnce(const ProjectilePatchInfo& a_info, RE::NiAVObject* a_root)
	{
		if (!g_settings.dumpSceneTree || !a_root) {
			return;
		}

		const auto key = a_info.modelPath.empty() ? a_info.editorID : a_info.modelPath;
		if (!g_loggedSceneTreeModels.insert(key).second) {
			return;
		}

		SKSE::log::info(
			"SCENE begin: editorID={}, model={}, root={:X}",
			a_info.editorID,
			a_info.modelPath,
			reinterpret_cast<std::uintptr_t>(a_root));
		std::uint32_t objectCount{};
		std::unordered_set<std::uintptr_t> visited;
		LogSceneObject(a_root, {}, 0, 0, objectCount, visited);
		SKSE::log::info("SCENE end: editorID={}, model={}, objectCount={}", a_info.editorID, a_info.modelPath, objectCount);
	}

	[[nodiscard]] std::uint8_t PhaseMask(std::string_view a_phase)
	{
		if (a_phase == "3d-loaded") {
			return 1u << 0;
		}
		if (a_phase == "pre-update") {
			return 1u << 1;
		}
		return 1u << 2;
	}

	VisualProjectileState& GetVisualState(RE::ConeProjectile* a_projectile, RE::NiAVObject* a_root)
	{
		const auto projectileKey = reinterpret_cast<std::uintptr_t>(a_projectile);
		const auto rootKey = reinterpret_cast<std::uintptr_t>(a_root);

		if (!g_visualStates.contains(projectileKey) && g_visualStates.size() >= kMaxTrackedVisualProjectiles) {
			const auto oldest = std::ranges::min_element(
				g_visualStates,
				{},
				[](const auto& a_entry) { return a_entry.second.lastTouched; });
			if (oldest != g_visualStates.end()) {
				g_visualStates.erase(oldest);
			}
		}

		auto& state = g_visualStates[projectileKey];
		state.lastTouched = ++g_visualStateClock;
		if (state.root != rootKey) {
			state.root = rootKey;
			state.lastDistance = -1.0f;
			state.originalRootToProjectileZ = 0.0f;
			state.hasOriginalRootToProjectileZ = false;
			state.lastLoggedVisualScale = -1.0f;
			state.loggedPhaseMask = 0;
			state.geometries.clear();
			state.v12Baselines.clear();
		}

		return state;
	}

	[[nodiscard]] bool NearlyEqual(float a_lhs, float a_rhs)
	{
		return std::abs(a_lhs - a_rhs) <= 1.0e-4f;
	}

	std::uint32_t ApplyGeometryWorldScale(
		RE::NiAVObject* a_object,
		VisualProjectileState& a_state,
		float a_scale)
	{
		if (!a_object) {
			return 0;
		}

		std::uint32_t count{};
		if (auto* geometry = a_object->AsGeometry()) {
			const auto key = reinterpret_cast<std::uintptr_t>(geometry);
			auto [it, inserted] = a_state.geometries.try_emplace(key);
			auto& geometryState = it->second;

			// Native UpdateImpl owns local transforms and controller simulation. This
			// path touches only the final geometry world scale after that update. If
			// native code produced a fresh world scale, accept it as this frame's base;
			// otherwise reuse the saved base to prevent multiplication accumulation.
			if (inserted || !geometryState.hasLastApplied || !NearlyEqual(geometryState.lastApplied, geometry->world.scale)) {
				geometryState.baseline = geometry->world.scale;
			}

			geometry->world.scale = geometryState.baseline * a_scale;
			geometryState.lastApplied = geometry->world.scale;
			geometryState.hasLastApplied = true;
			geometry->UpdateWorldBound();
			++count;
		}

		if (auto* node = a_object->AsNode()) {
			for (auto& childPtr : node->GetChildren()) {
				count += ApplyGeometryWorldScale(childPtr.get(), a_state, a_scale);
			}
		}

		return count;
	}

	void AccumulateGeometryMetrics(RE::NiAVObject* a_object, GeometryMetrics& a_metrics)
	{
		if (!a_object) {
			return;
		}

		if (a_object->AsGeometry()) {
			++a_metrics.count;
			a_metrics.minWorldScale = std::min(a_metrics.minWorldScale, a_object->world.scale);
			a_metrics.maxWorldScale = std::max(a_metrics.maxWorldScale, a_object->world.scale);
			a_metrics.maxWorldBoundRadius = std::max(a_metrics.maxWorldBoundRadius, a_object->worldBound.radius);
		}

		if (auto* node = a_object->AsNode()) {
			for (auto& childPtr : node->GetChildren()) {
				AccumulateGeometryMetrics(childPtr.get(), a_metrics);
			}
		}
	}

	[[nodiscard]] GeometryMetrics GetGeometryMetrics(RE::NiAVObject* a_root)
	{
		GeometryMetrics metrics;
		AccumulateGeometryMetrics(a_root, metrics);
		if (metrics.count == 0) {
			metrics.minWorldScale = 0.0f;
		}
		return metrics;
	}

	[[nodiscard]] bool EndsWithInsensitive(std::string_view a_value, std::string_view a_suffix)
	{
		if (a_suffix.size() > a_value.size()) {
			return false;
		}

		const auto tail = a_value.substr(a_value.size() - a_suffix.size());
		return std::ranges::equal(tail, a_suffix, [](unsigned char a_lhs, unsigned char a_rhs) {
			return std::tolower(a_lhs) == std::tolower(a_rhs);
		});
	}

	[[nodiscard]] float SampleCurve(std::span<const CurvePoint> a_curve, float a_distance)
	{
		if (a_curve.empty()) {
			return 0.0f;
		}
		if (a_distance <= a_curve.front().distance) {
			return a_curve.front().halfWidth;
		}
		if (a_distance >= a_curve.back().distance) {
			return a_curve.back().halfWidth;
		}

		const auto right = std::ranges::upper_bound(a_curve, a_distance, {}, &CurvePoint::distance);
		const auto& lhs = *(right - 1);
		const auto& rhs = *right;
		const auto span = rhs.distance - lhs.distance;
		const auto alpha = span > 0.0f ? (a_distance - lhs.distance) / span : 0.0f;
		return std::lerp(lhs.halfWidth, rhs.halfWidth, alpha);
	}

	[[nodiscard]] bool IsVoicePushProjectile03Model(const ProjectilePatchInfo& a_info)
	{
		return EndsWithInsensitive(a_info.modelPath, "magic\\voicepushprojectile03.nif") ||
		       EndsWithInsensitive(a_info.modelPath, "magic/voicepushprojectile03.nif");
	}

	[[nodiscard]] bool IsVoiceFlameWaveProject03Model(const ProjectilePatchInfo& a_info)
	{
		return EndsWithInsensitive(a_info.modelPath, "magic\\voiceflamewaveproject03.nif") ||
		       EndsWithInsensitive(a_info.modelPath, "magic/voiceflamewaveproject03.nif");
	}

	[[nodiscard]] float GetCalibrationWeight(const ProjectilePatchInfo& a_info, float a_distance)
	{
		if (!g_settings.useVanillaNifCalibrations) {
			return 0.0f;
		}

		if (IsVoicePushProjectile03Model(a_info)) {
			return a_distance <= kVoicePushProjectile03Curve.back().distance ? 1.0f : 0.0f;
		}
		if (IsVoiceFlameWaveProject03Model(a_info)) {
			constexpr float fadeStart = 2000.0f;
			const auto fadeEnd = kVoiceFlameWaveProject03Curve.back().distance;
			if (a_distance <= fadeStart) {
				return 1.0f;
			}
			if (a_distance < fadeEnd) {
				return (fadeEnd - a_distance) / (fadeEnd - fadeStart);
			}
		}

		return 0.0f;
	}

	[[nodiscard]] float GetMeasuredVanillaHalfWidth(const ProjectilePatchInfo& a_info, float a_distance)
	{
		if (GetCalibrationWeight(a_info, a_distance) <= 0.0f) {
			return 0.0f;
		}

		if (IsVoicePushProjectile03Model(a_info)) {
			return SampleCurve(kVoicePushProjectile03Curve, a_distance);
		}
		if (IsVoiceFlameWaveProject03Model(a_info)) {
			return SampleCurve(kVoiceFlameWaveProject03Curve, a_distance);
		}

		return 0.0f;
	}

	[[nodiscard]] RE::BGSProjectile* GetProjectileBase(RE::ConeProjectile* a_projectile)
	{
		if (!a_projectile) {
			return nullptr;
		}

		auto* baseObject = a_projectile->GetObjectReference();
		return baseObject ? baseObject->As<RE::BGSProjectile>() : nullptr;
	}

	[[nodiscard]] ProjectilePatchInfo& GetOrCreatePatchInfo(RE::ConeProjectile* a_projectile, RE::BGSProjectile* a_base)
	{
		auto [it, inserted] = g_projectilePatches.try_emplace(a_base->formID);
		auto& info = it->second;
		if (inserted) {
			const auto& coneData = a_projectile->GetConeRuntimeData();
			const auto originalConeSpread = std::max(0.0f, a_base->data.coneSpread);
			const auto originalConeTangent = std::max(0.0f, coneData.coneAngleTangent > 0.0f ? coneData.coneAngleTangent : HalfAngleTan(originalConeSpread));
			const auto originalInitialCollisionRadius = std::max(1.0f, coneData.initialCollisionSphereRadius > 0.0f ? coneData.initialCollisionSphereRadius : a_base->data.collisionRadius);

			const auto targetConeSpread = std::max(originalConeSpread, g_settings.targetConeDegrees);
			const auto targetConeTangent = std::max(originalConeTangent, TargetConeTangent(originalConeTangent, originalConeSpread, targetConeSpread));
			const auto targetInitialCollisionRadius = std::max(originalInitialCollisionRadius, g_settings.minimumInitialCollisionRadius);

			const auto* editorID = a_base->GetFormEditorID();
			const auto* modelPath = a_base->GetModel();
			info = ProjectilePatchInfo{
				originalConeSpread,
				originalConeTangent,
				originalInitialCollisionRadius,
				targetConeSpread,
				targetConeTangent,
				targetInitialCollisionRadius,
				editorID ? editorID : "",
				modelPath ? modelPath : ""
			};

			if (g_settings.logMatches) {
				SKSE::log::info(
					"Tracking shout cone projectile {} [{:08X}]: model={}, cone {} -> {}, tangent {} -> {}, initialCollision {} -> {}",
					info.editorID,
					a_base->formID,
					info.modelPath,
					info.originalConeSpread,
					info.targetConeSpread,
					info.originalConeTangent,
					info.targetConeTangent,
					info.originalInitialCollisionRadius,
					info.targetInitialCollisionRadius);
			}
		}

		return info;
	}

	void PatchRuntimeCollision(RE::ConeProjectile* a_projectile, const ProjectilePatchInfo& a_info)
	{
		if (g_settings.patchRuntimeCollision) {
			auto& coneData = a_projectile->GetConeRuntimeData();
			coneData.coneAngleTangent = std::max(coneData.coneAngleTangent, a_info.targetConeTangent);
			coneData.initialCollisionSphereRadius = std::max(coneData.initialCollisionSphereRadius, a_info.targetInitialCollisionRadius);
			if (coneData.collisionShape) {
				coneData.collisionShape->radius = std::max(coneData.collisionShape->radius, a_info.targetInitialCollisionRadius);
			}
		}

	}

	[[nodiscard]] VisualScaleResult ComputeVisualScale(RE::ConeProjectile* a_projectile, const ProjectilePatchInfo& a_info)
	{
		VisualScaleResult result;
		if (!g_settings.patchRuntimeCollision) {
			return result;
		}

		const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		const auto distance = std::max(0.0f, runtimeData.distanceMoved);
		result.originalRadius = std::max(1.0f, a_info.originalInitialCollisionRadius + distance * a_info.originalConeTangent);
		result.targetRadius = std::max(result.originalRadius, a_info.targetInitialCollisionRadius + distance * a_info.targetConeTangent);
		result.collisionEnvelopeScale = result.targetRadius / result.originalRadius;
		if (g_settings.useV12VisualPath) {
			if (g_settings.distanceVisualScale) {
				result.mode = "v1.2-local-fixed-plus-v1.4.7-distance-envelope";
				// Apply v1.4.7's relative cone-envelope term over v1.3's fixed
				// scale, but intentionally use the original initial radius in both
				// numerator and denominator. The fixed 4x baseline already covers the
				// origin; only the distance-dependent cone-angle difference is added.
				// No damping or upper clamp is applied.
				const auto distanceTargetRadius = std::max(
					result.originalRadius,
					a_info.originalInitialCollisionRadius + distance * a_info.targetConeTangent);
				result.distanceEnvelopeScale = distanceTargetRadius / result.originalRadius;
				result.scale = g_settings.visualScale * result.distanceEnvelopeScale;
			} else {
				result.mode = "v1.2-local-fixed-scale";
				result.scale = g_settings.visualScale;
			}
			return result;
		}

		result.calibrationWeight = GetCalibrationWeight(a_info, distance);
		result.measuredHalfWidth = GetMeasuredVanillaHalfWidth(a_info, distance);

		if (result.measuredHalfWidth > 1.0f && result.calibrationWeight > 0.0f) {
			result.mode = "measured-nif-with-collision-floor";
			const auto geometryScale = std::max(result.collisionEnvelopeScale, result.targetRadius / result.measuredHalfWidth);
			result.scale = std::lerp(result.collisionEnvelopeScale, geometryScale, result.calibrationWeight);
		} else {
			result.scale = result.collisionEnvelopeScale;
		}
		result.scale = std::max(1.0f, result.scale);

		return result;
	}

	[[nodiscard]] ProjectilePatchInfo* GetPatchInfo(RE::ConeProjectile* a_projectile)
	{
		if (!g_settings.enabled || !a_projectile) {
			return nullptr;
		}

		auto* projectileBase = GetProjectileBase(a_projectile);
		if (!projectileBase) {
			return nullptr;
		}

		if (!IsShoutConeProjectile(a_projectile)) {
			if (g_settings.logMatches && g_loggedRejectedProjectiles.insert(projectileBase->formID).second) {
				const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
				const auto* spell = runtimeData.spell;
				const auto* editorID = projectileBase->GetFormEditorID();
				SKSE::log::info(
					"Rejected cone projectile {} [{:08X}]: spell={:08X}, spellType={}, requireVoicePower={}, requirePlayerShooter={}",
					editorID ? editorID : "",
					projectileBase->formID,
					spell ? spell->formID : 0,
					spell ? static_cast<std::int32_t>(spell->GetSpellType()) : -1,
					g_settings.requireVoicePower,
					g_settings.requirePlayerShooter);
			}
			return nullptr;
		}

		return std::addressof(GetOrCreatePatchInfo(a_projectile, projectileBase));
	}

	void ApplyRuntimePatch(RE::ConeProjectile* a_projectile, std::string_view a_phase)
	{
		auto* info = GetPatchInfo(a_projectile);
		if (!info) {
			return;
		}

		PatchRuntimeCollision(a_projectile, *info);
		const auto isSoulTear = IsSoulTearProjectile(a_projectile, *info);
		if (isSoulTear && g_settings.logMatches && g_loggedSoulTearVisualModes.insert(info->editorID).second) {
			SKSE::log::info(
				"Soul Tear VFX mode: projectileEditorID={}, model={}; original NIF receives root scaling from 4x through the uncapped distance envelope plus density compensation, while v1.2 core-node scale/translation is skipped",
				info->editorID,
				info->modelPath);
		}
		if (a_phase == "pre-update" && !g_settings.useV12VisualPath) {
			return;
		}

		if (g_settings.patchVisuals) {
			auto* root = a_projectile->Get3D();
			if (!root) {
				return;
			}

			DumpSceneTreeOnce(*info, root);
			const auto scaleResult = ComputeVisualScale(a_projectile, *info);
			auto& visualState = GetVisualState(a_projectile, root);
			const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
			if (visualState.lastDistance >= 0.0f && runtimeData.distanceMoved + 0.01f < visualState.lastDistance) {
				visualState.geometries.clear();
				visualState.v12Baselines.clear();
				visualState.lastLoggedVisualScale = -1.0f;
				visualState.loggedPhaseMask = 0;
			}
			visualState.lastDistance = runtimeData.distanceMoved;
			const auto beforeMetrics = GetGeometryMetrics(root);

			std::uint32_t visualTargetCount{};
			if (g_settings.useV12VisualPath) {
				if (!visualState.hasOriginalRootToProjectileZ) {
					visualState.originalRootToProjectileZ =
						root->local.translate.z - a_projectile->GetPositionZ();
					visualState.hasOriginalRootToProjectileZ = true;
				}
				visualTargetCount = CaptureAndScaleV12Default(
					root,
					visualState.v12Baselines,
					scaleResult.scale,
					true,
					false,
					false,
					!isSoulTear);
				// Preserve v1.3.1's visual transforms exactly, then move the complete
				// VFX root by one constant world-Z offset. The root follows the current
				// projectile position; neither distance nor visual scale affects +120.
				root->local.translate.z =
					a_projectile->GetPositionZ() +
					visualState.originalRootToProjectileZ +
					g_settings.visualRootZOffset;
				RE::NiUpdateData updateData{};
				root->UpdateTransformAndBounds(updateData);
			} else {
				visualTargetCount = ApplyGeometryWorldScale(root, visualState, scaleResult.scale);
			}
			const auto afterMetrics = GetGeometryMetrics(root);
			DensityMetrics densityMetrics;
			const auto densityExclusion = GetDensityExclusion(a_projectile, *info);
			if (g_settings.densityCompensation &&
			    densityExclusion.excluded &&
			    a_phase != "pre-update") {
				const auto exclusionKey = info->editorID + "|" + densityExclusion.spellEditorID + "|" + densityExclusion.token;
				if (g_loggedDensityExclusions.insert(exclusionKey).second) {
					SKSE::log::info(
						"DENSITY excluded: projectileEditorID={}, spellEditorID={}, model={}, matchedToken={}, visualScale={} and collision correction remain active",
						info->editorID,
						densityExclusion.spellEditorID,
						info->modelPath,
						densityExclusion.token,
						scaleResult.scale);
				}
			}
			if (g_settings.useV12VisualPath &&
			    g_settings.densityCompensation &&
			    !densityExclusion.excluded &&
			    a_phase != "pre-update") {
				std::unordered_set<std::uintptr_t> visitedShaders;
				ApplyVfxDensityCompensation(root, g_settings.densityGain, densityMetrics, visitedShaders);
			}
			const auto densityTargetCount = densityMetrics.opacityTargets + densityMetrics.additiveTargets;
			if (densityTargetCount == 0) {
				densityMetrics.minBefore = 0.0f;
				densityMetrics.minAfter = 0.0f;
			}

			const auto phaseMask = PhaseMask(a_phase);
			const auto shouldLogFixedScalePhase = (visualState.loggedPhaseMask & phaseMask) == 0;
			const auto shouldLogNormalScale =
				visualState.lastLoggedVisualScale < 0.0f ||
				std::abs(scaleResult.scale - visualState.lastLoggedVisualScale) >= 0.1f;
			const auto hasDynamicV12Scale =
				g_settings.useV12VisualPath &&
				g_settings.distanceVisualScale;
			if (g_settings.logMatches &&
			    (g_settings.useV12VisualPath && !hasDynamicV12Scale ? shouldLogFixedScalePhase : shouldLogNormalScale)) {
				SKSE::log::info(
					"{} VFX correction applied: phase={}, mode={}, model={}, distanceMoved={}, correctionScale={}, collisionEnvelopeScale={}, distanceEnvelopeScale={}, calibrationWeight={}, originalRadius={}, targetRadius={}, measuredHalfWidth={}, visualTargets={}, densityEnabled={}, densityExcluded={}, densityExclusionToken={}, densityGain={}, densityOpacityTargets={}, densityAdditiveTargets={}, densityBefore=[{},{}], densityAfter=[{},{}], geometryCount={}, geometryWorldScaleBefore=[{},{}], geometryWorldScaleAfter=[{},{}], maxWorldBoundRadiusBefore={}, maxWorldBoundRadiusAfter={}, rootLocalScale={}, rootWorldScale={}, rootPreviousWorldScale={}",
					info->editorID,
					a_phase,
					scaleResult.mode,
					info->modelPath,
					runtimeData.distanceMoved,
					scaleResult.scale,
					scaleResult.collisionEnvelopeScale,
					scaleResult.distanceEnvelopeScale,
					scaleResult.calibrationWeight,
					scaleResult.originalRadius,
					scaleResult.targetRadius,
					scaleResult.measuredHalfWidth,
					visualTargetCount,
					g_settings.densityCompensation,
					densityExclusion.excluded,
					densityExclusion.token,
					g_settings.densityGain,
					densityMetrics.opacityTargets,
					densityMetrics.additiveTargets,
					densityMetrics.minBefore,
					densityMetrics.maxBefore,
					densityMetrics.minAfter,
					densityMetrics.maxAfter,
					afterMetrics.count,
					beforeMetrics.minWorldScale,
					beforeMetrics.maxWorldScale,
					afterMetrics.minWorldScale,
					afterMetrics.maxWorldScale,
					beforeMetrics.maxWorldBoundRadius,
					afterMetrics.maxWorldBoundRadius,
					root->local.scale,
					root->world.scale,
					root->previousWorld.scale);
				visualState.lastLoggedVisualScale = scaleResult.scale;
				visualState.loggedPhaseMask |= phaseMask;
			}
		}
	}

	struct ConeProjectileUpdateHook
	{
		static void thunk(RE::ConeProjectile* a_projectile, float a_delta)
		{
			if (!g_updateHookObserved) {
				g_updateHookObserved = true;
				SKSE::log::info("ConeProjectile::UpdateImpl hook observed at runtime");
			}
			// Patch collision before native UpdateImpl, then reapply the verified v1.2
			// local-transform path before and after the native projectile update.
			ApplyRuntimePatch(a_projectile, "pre-update");
			func(a_projectile, a_delta);
			ApplyRuntimePatch(a_projectile, "post-update");
		}

		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct ConeProjectileHandle3DLoadedHook
	{
		static void thunk(RE::ConeProjectile* a_projectile)
		{
			func(a_projectile);
			if (!g_3DLoadedHookObserved) {
				g_3DLoadedHookObserved = true;
				SKSE::log::info("ConeProjectile::Handle3DLoaded hook observed at runtime");
			}
			ApplyRuntimePatch(a_projectile, "3d-loaded");
		}

		static inline REL::Relocation<decltype(thunk)> func;
	};

	void InstallHooks()
	{
		if (g_hooksInstalled) {
			return;
		}

		auto vtable = REL::Relocation<std::uintptr_t>(RE::ConeProjectile::VTABLE[0]);
		ConeProjectileUpdateHook::func = vtable.write_vfunc(0xAB, ConeProjectileUpdateHook::thunk);
		ConeProjectileHandle3DLoadedHook::func = vtable.write_vfunc(0xC0, ConeProjectileHandle3DLoadedHook::thunk);
		g_hooksInstalled = true;
		SKSE::log::info("Installed True Cone Shouts ConeProjectile hooks during plugin load");
	}
}

SKSEPluginVersion = []() constexpr {
	SKSE::PluginVersionData data;
	data.PluginVersion({ 1, 4, 1, 0 });
	data.PluginName("ConeShoutRuntimeVisuals");
	data.AuthorName("dickmna");
	data.UsesAddressLibrary();
	data.UsesUpdatedStructs();
	data.CompatibleVersions({ { 1, 7, 104, 0 } });
	data.MinimumRequiredXSEVersion({ 2, 3, 1, 0 });
	return data;
}();

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);

	auto logPath = SKSE::log::log_directory();
	if (logPath) {
		*logPath /= "ConeShoutRuntimeVisuals.log";
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logPath->string(), true);
		auto log = std::make_shared<spdlog::logger>(std::string("global log"), std::move(sink));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
	}

	// Check before loading settings or writing either ConeProjectile vtable hook.
	// The release is restricted to the Steam runtime whose structure layouts were
	// reviewed against CommonLibSSE-NG 10.0.1; its bundled library also supports
	// other runtimes, which are not validated by this plugin release.
	if (a_skse->RuntimeVersion() != REL::Version{ 1, 7, 104, 0 }) {
		SKSE::log::error("True Cone Shouts 1.4.1 requires Steam Skyrim 1.7.104; refusing to install hooks on {}",
			a_skse->RuntimeVersion().string());
		return false;
	}

	LoadSettings();
	InstallHooks();
	SKSE::log::info("ConeShoutRuntimeVisuals v1.4.1 loaded (CommonLibSSE-NG 10.0.1; Skyrim 1.7.104; SKSE 2.3.1)");
	return true;
}
