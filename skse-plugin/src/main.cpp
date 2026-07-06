#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <spdlog/sinks/basic_file_sink.h>
#include <string>
#include <string_view>
#include <unordered_map>

namespace
{
	constexpr float kPi = 3.14159265358979323846f;

	struct Settings
	{
		bool enabled{ true };
		bool requirePlayerShooter{ false };
		bool requireVoicePower{ true };
		bool patchRuntimeCollision{ true };
		bool patchVisuals{ true };
		bool scaleAllVisualNodes{ true };
		bool scaleRootVisualNode{ true };
		bool scaleCoreVisualNodesWhenRootScaled{ true };
		bool useAbsoluteVisualConeScaling{ true };
		float targetConeDegrees{ 15.0f };
		float minimumInitialCollisionRadius{ 32.0f };
		float visualReferenceRadius{ 256.0f };
		float maxVisualScale{ 8.0f };
		float coreVisualScaleFactor{ 0.35f };
		float maxCoreVisualScale{ 2.5f };
		bool applyNodeScale{ true };
		bool applyNodeTranslation{ true };
		bool logMatches{ false };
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
	};

	struct BaselineTransform
	{
		RE::NiPoint3 translate;
		float scale;
	};

	struct VisualProjectileState
	{
		std::uintptr_t root;
		std::unordered_map<std::uintptr_t, BaselineTransform> baselines;
	};

	constexpr std::size_t kMaxTrackedVisualProjectiles = 256;

	Settings g_settings;
	std::unordered_map<std::uintptr_t, VisualProjectileState> g_visualStates;
	std::unordered_map<std::uint32_t, ProjectilePatchInfo> g_projectilePatches;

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
				} else if (key == "ScaleAllVisualNodes") {
					g_settings.scaleAllVisualNodes = ParseBool(value, g_settings.scaleAllVisualNodes);
				} else if (key == "ScaleRootVisualNode") {
					g_settings.scaleRootVisualNode = ParseBool(value, g_settings.scaleRootVisualNode);
				} else if (key == "ScaleCoreVisualNodesWhenRootScaled") {
					g_settings.scaleCoreVisualNodesWhenRootScaled = ParseBool(value, g_settings.scaleCoreVisualNodesWhenRootScaled);
				} else if (key == "UseAbsoluteVisualConeScaling") {
					g_settings.useAbsoluteVisualConeScaling = ParseBool(value, g_settings.useAbsoluteVisualConeScaling);
				} else if (key == "TargetConeDegrees") {
					g_settings.targetConeDegrees = ParseFloat(value, g_settings.targetConeDegrees);
				} else if (key == "MinimumInitialCollisionRadius") {
					g_settings.minimumInitialCollisionRadius = ParseFloat(value, g_settings.minimumInitialCollisionRadius);
				} else if (key == "VisualReferenceRadius") {
					g_settings.visualReferenceRadius = ParseFloat(value, g_settings.visualReferenceRadius);
				} else if (key == "MaxVisualScale") {
					g_settings.maxVisualScale = ParseFloat(value, g_settings.maxVisualScale);
				} else if (key == "CoreVisualScaleFactor") {
					g_settings.coreVisualScaleFactor = ParseFloat(value, g_settings.coreVisualScaleFactor);
				} else if (key == "MaxCoreVisualScale") {
					g_settings.maxCoreVisualScale = ParseFloat(value, g_settings.maxCoreVisualScale);
				} else if (key == "ApplyNodeScale") {
					g_settings.applyNodeScale = ParseBool(value, g_settings.applyNodeScale);
				} else if (key == "ApplyNodeTranslation") {
					g_settings.applyNodeTranslation = ParseBool(value, g_settings.applyNodeTranslation);
				} else if (key == "LogMatches") {
					g_settings.logMatches = ParseBool(value, g_settings.logMatches);
				}
			}
		}

		SKSE::log::info(
			"ConeShoutRuntimeVisuals settings: enabled={}, requirePlayerShooter={}, requireVoicePower={}, targetCone={}, minimumInitialCollisionRadius={}, patchRuntimeCollision={}, patchVisuals={}",
			g_settings.enabled,
			g_settings.requirePlayerShooter,
			g_settings.requireVoicePower,
			g_settings.targetConeDegrees,
			g_settings.minimumInitialCollisionRadius,
			g_settings.patchRuntimeCollision,
			g_settings.patchVisuals);
	}

	[[nodiscard]] bool StartsWith(std::string_view a_value, std::string_view a_prefix)
	{
		return a_value.size() >= a_prefix.size() && a_value.substr(0, a_prefix.size()) == a_prefix;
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

	[[nodiscard]] bool IsScalableVisualNode(const RE::NiAVObject* a_object)
	{
		if (!a_object) {
			return false;
		}

		const auto* rawName = a_object->name.c_str();
		if (!rawName || rawName[0] == '\0') {
			return g_settings.scaleAllVisualNodes;
		}

		if (g_settings.scaleAllVisualNodes) {
			return true;
		}

		const std::string_view name{ rawName };
		return StartsWith(name, "RefractMesh") ||
		       StartsWith(name, "Trail") ||
		       StartsWith(name, "Wisps") ||
		       StartsWith(name, "AddOnNode") ||
		       StartsWith(name, "PushMuzFlashDust") ||
		       StartsWith(name, "TimeHelper");
	}

	[[nodiscard]] bool IsCoreVisualNode(const RE::NiAVObject* a_object)
	{
		if (!a_object) {
			return false;
		}

		const auto* rawName = a_object->name.c_str();
		if (!rawName || rawName[0] == '\0') {
			return false;
		}

		const std::string_view name{ rawName };
		return StartsWith(name, "GeoSphere") ||
		       StartsWith(name, "HandObject") ||
		       StartsWith(name, "Cylinder") ||
		       StartsWith(name, "Gravity") ||
		       StartsWith(name, "StripParticleMover") ||
		       StartsWith(name, "PArray") ||
		       StartsWith(name, "PBomb");
	}

	[[nodiscard]] float ComputeCoreVisualScale(float a_visualScale)
	{
		const auto factor = std::clamp(g_settings.coreVisualScaleFactor, 0.0f, 1.0f);
		const auto maxScale = std::max(1.0f, g_settings.maxCoreVisualScale);
		const auto unclamped = 1.0f + (std::max(1.0f, a_visualScale) - 1.0f) * factor;
		return std::clamp(unclamped, 1.0f, maxScale);
	}

	VisualProjectileState& GetVisualState(RE::ConeProjectile* a_projectile, RE::NiAVObject* a_root)
	{
		const auto projectileKey = reinterpret_cast<std::uintptr_t>(a_projectile);
		const auto rootKey = reinterpret_cast<std::uintptr_t>(a_root);

		if (!g_visualStates.contains(projectileKey) && g_visualStates.size() >= kMaxTrackedVisualProjectiles) {
			g_visualStates.clear();
		}

		auto& state = g_visualStates[projectileKey];
		if (state.root != rootKey) {
			state.root = rootKey;
			state.baselines.clear();
		}

		return state;
	}

	void CaptureAndScale(
		RE::NiAVObject* a_object,
		std::unordered_map<std::uintptr_t, BaselineTransform>& a_baselines,
		float a_scale,
		bool a_isRoot,
		bool a_rootScaled,
		bool a_coreScaledAncestor)
	{
		if (!a_object) {
			return;
		}

		const auto key = reinterpret_cast<std::uintptr_t>(a_object);
		const auto [it, inserted] = a_baselines.try_emplace(
			key,
			BaselineTransform{
				a_object->local.translate,
				a_object->local.scale,
			});

		const auto scaleThisRoot = a_isRoot && g_settings.scaleRootVisualNode;
		const auto scaleThisChild = !a_isRoot && !a_rootScaled && IsScalableVisualNode(a_object);
		const auto scaleThisCoreChild = !a_isRoot &&
		                                a_rootScaled &&
		                                !a_coreScaledAncestor &&
		                                g_settings.scaleCoreVisualNodesWhenRootScaled &&
		                                IsCoreVisualNode(a_object);
		const auto scaleThisObject = scaleThisRoot || scaleThisChild;
		const auto objectScale = scaleThisCoreChild ? ComputeCoreVisualScale(a_scale) : a_scale;

		if (scaleThisObject || scaleThisCoreChild) {
			auto& local = a_object->local;
			if (!a_isRoot && g_settings.applyNodeTranslation) {
				local.translate.x = it->second.translate.x * objectScale;
				local.translate.z = it->second.translate.z * objectScale;
				local.translate.y = it->second.translate.y;
			}
			if (g_settings.applyNodeScale) {
				local.scale = it->second.scale * objectScale;
			}
		}

		if (auto* node = a_object->AsNode()) {
			const auto rootScaled = a_rootScaled || (scaleThisRoot && g_settings.applyNodeScale);
			const auto coreScaledAncestor = a_coreScaledAncestor || (scaleThisCoreChild && g_settings.applyNodeScale);
			for (auto& childPtr : node->GetChildren()) {
				if (auto* child = childPtr.get()) {
					CaptureAndScale(child, a_baselines, a_scale, false, rootScaled, coreScaledAncestor);
				}
			}
		}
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
			info = ProjectilePatchInfo{
				originalConeSpread,
				originalConeTangent,
				originalInitialCollisionRadius,
				targetConeSpread,
				targetConeTangent,
				targetInitialCollisionRadius,
				editorID ? editorID : ""
			};

			if (g_settings.logMatches) {
				SKSE::log::info(
					"Tracking shout cone projectile {} [{:08X}]: cone {} -> {}, tangent {} -> {}, initialCollision {} -> {}",
					info.editorID,
					a_base->formID,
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

	[[nodiscard]] float ComputeVisualScale(RE::ConeProjectile* a_projectile, const ProjectilePatchInfo& a_info)
	{
		const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		const auto distance = std::max(0.0f, runtimeData.distanceMoved);
		if (g_settings.useAbsoluteVisualConeScaling) {
			const auto referenceRadius = std::max(1.0f, g_settings.visualReferenceRadius);
			const auto targetRadius = std::max(referenceRadius, referenceRadius + distance * a_info.targetConeTangent);
			const auto unclamped = targetRadius / referenceRadius;
			return std::clamp(unclamped, 1.0f, std::max(1.0f, g_settings.maxVisualScale));
		}

		const auto originalRadius = std::max(1.0f, a_info.originalInitialCollisionRadius + distance * a_info.originalConeTangent);
		const auto targetRadius = std::max(originalRadius, a_info.targetInitialCollisionRadius + distance * a_info.targetConeTangent);
		const auto unclamped = targetRadius / originalRadius;
		return std::clamp(unclamped, 1.0f, std::max(1.0f, g_settings.maxVisualScale));
	}

	void ApplyRuntimePatch(RE::ConeProjectile* a_projectile)
	{
		if (!g_settings.enabled || !a_projectile) {
			return;
		}

		if (!IsShoutConeProjectile(a_projectile)) {
			return;
		}

		auto* projectileBase = GetProjectileBase(a_projectile);
		if (!projectileBase) {
			return;
		}

		auto& info = GetOrCreatePatchInfo(a_projectile, projectileBase);
		PatchRuntimeCollision(a_projectile, info);

		if (g_settings.patchVisuals) {
			auto* root = a_projectile->Get3D();
			if (!root) {
				return;
			}

			const auto scale = ComputeVisualScale(a_projectile, info);
			auto& visualState = GetVisualState(a_projectile, root);
			CaptureAndScale(root, visualState.baselines, scale, true, false, false);

			RE::NiUpdateData updateData{};
			root->UpdateTransformAndBounds(updateData);

			if (g_settings.logMatches) {
				const auto& runtimeData = a_projectile->GetProjectileRuntimeData();
				SKSE::log::info(
					"{} distanceMoved={} visualScale={} effectiveRadius {} -> {}",
					info.editorID,
					runtimeData.distanceMoved,
					scale,
					info.originalInitialCollisionRadius + runtimeData.distanceMoved * info.originalConeTangent,
					info.targetInitialCollisionRadius + runtimeData.distanceMoved * info.targetConeTangent);
			}
		}
	}

	struct ConeProjectileUpdateHook
	{
		static void thunk(RE::ConeProjectile* a_projectile, float a_delta)
		{
			ApplyRuntimePatch(a_projectile);
			func(a_projectile, a_delta);
			if (g_settings.patchVisuals) {
				ApplyRuntimePatch(a_projectile);
			}
		}

		static inline REL::Relocation<decltype(thunk)> func;
	};

	struct ConeProjectileHandle3DLoadedHook
	{
		static void thunk(RE::ConeProjectile* a_projectile)
		{
			func(a_projectile);
			ApplyRuntimePatch(a_projectile);
		}

		static inline REL::Relocation<decltype(thunk)> func;
	};

	void InstallHooks()
	{
		auto vtable = REL::Relocation<std::uintptr_t>(RE::ConeProjectile::VTABLE[0]);
		ConeProjectileUpdateHook::func = vtable.write_vfunc(0xAB, ConeProjectileUpdateHook::thunk);
		ConeProjectileHandle3DLoadedHook::func = vtable.write_vfunc(0xC0, ConeProjectileHandle3DLoadedHook::thunk);
		SKSE::log::info("Installed ConeProjectile runtime visual hooks");
	}
}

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

	LoadSettings();
	InstallHooks();
	return true;
}
