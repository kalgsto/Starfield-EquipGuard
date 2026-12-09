// EquipGuard v1.0.0 -- Gear Swap Freeze Fix & Passive Ability OnSpellCast Storm Guard for Starfield 1.16.244.0+
// SPDX-License-Identifier: GPL-3.0-or-later WITH CommonLibSF-Modding-Exception
//
// End-user runtime dependencies ONLY:
//   1. Starfield Script Extender (SFSE 0.2.21+)
//   2. Address Library for SFSE Plugins (Format 5)
// Compile-time only (statically linked):
//   - CommonLibSF (REL, SFSE, spdlog, REX::W32) + SimpleIni (header-only)
// Zero .esm plugin, zero hardcoded FormIDs, zero third-party DLL dependencies.
//
// Primary-source binary anchors verified in Starfield.exe 1.16.244.0 (Starfield_1_16_244.gpr + versionlib-1-16-244-0.bin):
//   [Layer 1 -- Crew-Perk Guard + Cached Entry Point 0xEF Fallback]
//   - Spaceship::_anon_868C5992::SpaceshipEventHandler::vftable              : ADDRLIB_465787 (RVA 0x4D45A70)
//       slot 0 (+0x00): 0x14212B618 (~SpaceshipEventHandler)
//       slot 1 (+0x08): 0x142108CA0 (ADDRLIB_119815, ReceiveEvent(sink, PerkChanged::Event*) -> 0 kContinue)
//   - TESForm::formID                                                        : +0x28 (uint32_t, verified in ADDRLIB_47932 & ADDRLIB_119815)
//   - BGSPerk::flags                                                         : +0x63 (uint8_t; bit 0x08 = isCrewPerk, verified in ADDRLIB_40786 & ADDRLIB_67377)
//   - BGSPerk::rankData (verified in ADDRLIB_67616, ADDRLIB_67617, ADDRLIB_40786):
//       +0x88: const std::byte* rankBegin
//       +0x90: const std::byte* rankEnd
//       stride = 0x68 bytes per rank block; inside each rank block:
//         +0x18: uint32_t entryCount
//         +0x20: void* const* entries (BGSPerkEntry*[])
//   - BGSPerkEntry::GetType()                                                : vtable slot 4 (+0x20)
//       BGSAbilityPerkEntry::GetType()    (0x1402D4CE0): MOV EAX, 0x1; RET
//       BGSEntryPointPerkEntry::GetType() (0x14047D200): MOV EAX, 0x2; RET (kEntryPoint == 2)
//   - BGSEntryPointPerkEntry::entryPoint                                     : +0x10 (uint8_t, verified in ADDRLIB_67597 @ 0x140CA1ADB: MOVZX EAX, byte ptr [RDI+0x10])
//       0xEF (239) = kModShipSystemDamageMitigation (evaluated by ADDRLIB_120498 -> ADDRLIB_67378(0xEF, ...))
//
//   [Layer 2 -- Task-Queue Drain Scope Coalescer]
//   - TaskQueueDrain (bool(void* a_taskQueueHolder, float a_timeBudgetSeconds)): ADDRLIB_99961 (RVA 0x18BD1D0)
//       Exhaustive code xrefs verified via Ghidra list_xrefs:
//         Site 1: ADDRLIB_99398 (RVA 0x1885CB0) + 0x858 (0x141886508) -> E8 C3 6C 03 00 (CALL rel32 -> 0x1418BD1D0)
//         Site 2: ADDRLIB_99410 (RVA 0x1889470) + 0x34  (0x1418894A4) -> E8 27 3D 03 00 (CALL rel32 -> 0x1418BD1D0)
//         Site 3: ADDRLIB_97759 (RVA 0x17CA1E0) + 0x3E  (0x1417CA21E) -> E9 AD 2F 0F 00 (JMP  rel32 tail-call -> 0x1418BD1D0)
//   - Actor::OnPerkChanged (void(void* a_actor))                             : ADDRLIB_101223 (RVA 0x1954F20)
//       Exhaustive code xrefs verified via Ghidra list_xrefs:
//         Site 4: ADDRLIB_67616 (RVA 0xCA3910, BGSPerk::ApplyPerk)  + 0xC4 (0x140CA39D4) -> E8 47 15 CB 00 (CALL rel32 -> 0x141954F20)
//         Site 5: ADDRLIB_67617 (RVA 0xCA3B20, BGSPerk::RemovePerk) + 0x8D (0x140CA3BAD) -> E8 6E 13 CB 00 (CALL rel32 -> 0x141954F20)
//   - ReapplyWornArmorEnchantments (void(const void* a_cmd))                 : ADDRLIB_101865 (RVA 0x1997F10)
//       Hooked ONLY when [Diagnostics] bProfileEquipMs = true (ADDRLIB_101864+0x165 E8, ADDRLIB_101933+0x04 E9).
//
//   [Layer 3 -- Passive OnSpellCast Papyrus Event Filter]
//   - GameScript::BasicEventHandler BSTEventSink<TESSpellCastEvent>::vftable : ADDRLIB_465422 (RVA 0x4D42EE0)
//       slot 0 (+0x00): 0x1420F5044 (ADDRLIB_119468, ~BasicEventHandler this-adjuster thunk)
//       slot 1 (+0x08): 0x1420E9EC0 (ADDRLIB_119271, ReceiveEvent(sink, event) -> 0 kContinue)
//   - TESForm::GetFormByID(uint32_t)                                         : ADDRLIB_47401  (RVA 0x5DE3B0)
//   - TESForm::formType                                                      : +0x2E (0x1B = ENCH, 0x1C = SPEL)
//   - SpellItem primary vftable (0x144B21010):
//       +0x410 (slot 0x82) GetSpellType()   -> movzx eax, byte ptr [rcx+0x200]; ret
//       +0x420 (slot 0x84) GetCastingType() -> movzx eax, byte ptr [rcx+0x208]; ret
//       +0x4D0 (slot 0x9A) GetData()        -> lea   rax, [rcx+0x1F8]; ret
//   - SpellItem::Data (+0x1F8, verified via ADDRLIB_44582 / 44534 / 44599):
//       +0x08 (SpellItem + 0x200): uint8_t spellType
//       +0x10 (SpellItem + 0x208): uint8_t castingType
//
//   [Layer 4 -- Inventory/UI ActiveEffect Condition Memoization & Burst Cache]
//   - UiActiveEffectProjection (float(void* actor, uint8_t p2, uint8_t p3)) : ADDRLIB_1016586 (RVA 0x176C400)
//       x64 ABI verified via Starfield.exe 1.16.244.0 disassembly:
//         Args: RCX=Actor*, DL=uint8_t, R8B=uint8_t; Return: float in XMM0 (vmovss xmm0, [rsp+0x50]; ret)
//       12 verified 0xE8 callsites (primary UI: ADDRLIB_87934+0x56; secondary HUD/UI: 87950+0x67, 87983+0x5E,
//       85790+0x33A, 85795+0x126, 85812+0xF5, 84595+0x39B, 84600+0x293, 84663+0x327, 89298+0x1C6E, 89365+0x241, 109132+0x196).
//   - HasMagicEffectKeyword callee (uint8_t(void* magicTarget, void* kw))   : ADDRLIB_96671 (RVA 0x1761100)
//       x64 ABI verified: RCX=MagicTarget*, RDX=BGSKeyword*; Return: uint8_t (0/1) in AL (tested via test al, al)
//       Callsite: ADDRLIB_65299+0x38 (0x140BF30E8) -> E8 13 E0 B6 00
//   - WornHasKeyword callee (int32_t(void* actor, void* kw, uint8_t f1, uint8_t f2, uint64_t filterPtr)) : ADDRLIB_63619 (RVA 0xB6B750)
//       x64 ABI verified: RCX=Actor*, RDX=BGSKeyword*, R8B=uint8_t, R9B=uint8_t, [rsp+0x20]=uint64_t (64-bit QWORD!);
//       Return: int32_t count in EAX (mov eax, edi; ret; tested via test eax, eax)
//       Callsites: ADDRLIB_65300+0x77 (0x140BF31C7) and ADDRLIB_65300+0x9C (0x140BF31EC)

#include <PCH.h>

#pragma warning(push, 0)
#include <SimpleIni.h>
#pragma warning(pop)

#include <spdlog/sinks/basic_file_sink.h>

#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#	define NOMINMAX
#endif
#pragma warning(push, 0)
#include <Windows.h>
#pragma warning(pop)

namespace EquipGuard
{
	namespace Offsets
	{
		// Layer 1: SpaceshipEventHandler::ReceiveEvent(PerkChanged::Event*)
		inline constexpr std::uint32_t kSpaceshipPerkVtblID          = 465787u;  // RVA 0x4D45A70
		inline constexpr std::uint32_t kSpaceshipPerkReceiveEventID  = 119815u;  // RVA 0x2108CA0

		// Layer 2: Task-Queue Drain Scope Coalescer (ADDRLIB_99961 + Actor::OnPerkChanged ADDRLIB_101223)
		inline constexpr std::uint32_t kTaskQueueDrainCaller1ID     = 99398u;   // RVA 0x1885CB0
		inline constexpr std::size_t   kTaskQueueDrainCaller1Offset = 0x858u;   // E8 (CALL rel32 -> 99961)
		inline constexpr std::uint32_t kTaskQueueDrainCaller2ID     = 99410u;   // RVA 0x1889470
		inline constexpr std::size_t   kTaskQueueDrainCaller2Offset = 0x34u;    // E8 (CALL rel32 -> 99961)
		inline constexpr std::uint32_t kTaskQueueDrainCaller3ID     = 97759u;   // RVA 0x17CA1E0
		inline constexpr std::size_t   kTaskQueueDrainCaller3Offset = 0x3Eu;    // E9 (JMP  rel32 -> 99961)
		inline constexpr std::uint32_t kTaskQueueDrainTargetID      = 99961u;   // RVA 0x18BD1D0

		inline constexpr std::uint32_t kBGSPerkApplyPerkID          = 67616u;   // RVA 0xCA3910
		inline constexpr std::size_t   kApplyPerkOnChangedOffset    = 0xC4u;    // E8 (CALL rel32 -> 101223)
		inline constexpr std::uint32_t kBGSPerkRemovePerkID         = 67617u;   // RVA 0xCA3B20
		inline constexpr std::size_t   kRemovePerkOnChangedOffset   = 0x8Du;    // E8 (CALL rel32 -> 101223)
		inline constexpr std::uint32_t kActorOnPerkChangedID        = 101223u;  // RVA 0x1954F20

		inline constexpr std::uint8_t kOpcodeCallRel32               = 0xE8u;
		inline constexpr std::uint8_t kOpcodeJmpRel32                = 0xE9u;

		// Diagnostic Profiler (only patched when [Diagnostics] bProfileEquipMs = true)
		inline constexpr std::uint32_t kDoEquipCallerID          = 101544u;  // RVA 0x1975920
		inline constexpr std::size_t   kDoEquipCallOffset        = 0xD2u;    // E8 (CALL rel32 -> 100698)
		inline constexpr std::uint32_t kDoEquipTargetID          = 100698u;  // RVA 0x18F58C0
		inline constexpr std::uint32_t kDoUnequipCallerID        = 101545u;  // RVA 0x1975D40
		inline constexpr std::size_t   kDoUnequipCallOffset      = 0xCFu;    // E8 (CALL rel32 -> 100704)
		inline constexpr std::uint32_t kDoUnequipTargetID        = 100704u;  // RVA 0x18F7490
		inline constexpr std::size_t   kDoEquipReapply101864Off  = 0x58Au;   // E8 (CALL rel32 -> 101864)
		inline constexpr std::size_t   kDoUnequipReapply101864Off = 0x892u;  // E8 (CALL rel32 -> 101864)
		inline constexpr std::uint32_t kReapplyArmorCaller1ID    = 101864u;  // RVA 0x1997D90
		inline constexpr std::size_t   kReapplyArmorCaller1Offset = 0x165u;  // E8 (CALL rel32 -> 101865)
		inline constexpr std::uint32_t kReapplyArmorCaller2ID    = 101933u;  // RVA 0x199F600
		inline constexpr std::size_t   kReapplyArmorCaller2Offset = 0x04u;   // E9 (JMP  rel32 -> 101865)
		inline constexpr std::uint32_t kReapplyArmorTargetID     = 101865u;  // RVA 0x1997F10
		inline constexpr std::size_t   kDoEquipCtxActorOffset    = 0x08u;    // param_1[1] in ADDRLIB_100698
		inline constexpr std::size_t   kDoUnequipCtxActorOffset  = 0x00u;    // param_1[0] in ADDRLIB_100704
		inline constexpr std::uint32_t kPlayerRefFormID          = 0x00000014u;

		// Layer 3: GameScript::BasicEventHandler::ReceiveEvent(TESSpellCastEvent*)
		inline constexpr std::uint32_t kBasicEventHandlerSpellCastVtblID = 465422u;  // RVA 0x4D42EE0
		inline constexpr std::uint32_t kBasicEventHandlerReceiveEventID  = 119271u;  // RVA 0x20E9EC0
		inline constexpr std::uint32_t kTESFormGetFormByID               = 47401u;   // RVA 0x5DE3B0

		// Layer 4: Inventory/UI ActiveEffect Condition Memoization & Burst Cache (ADDRLIB_1016586)
		inline constexpr std::uint32_t kUiActiveEffect1016586ID = 1016586u;  // RVA 0x176C400

		struct Layer4CallerSiteDef
		{
			const char*   label;
			std::uint32_t callerID;
			std::size_t   callOffset;
		};

		inline constexpr std::array<Layer4CallerSiteDef, 12> kUiActiveEffect1016586Callers{ {
			{ "ADDRLIB_87934+0x56   -> ADDRLIB_1016586 (Primary UI)", 87934u, 0x56u },
			{ "ADDRLIB_87950+0x67   -> ADDRLIB_1016586", 87950u, 0x67u },
			{ "ADDRLIB_87983+0x5E   -> ADDRLIB_1016586", 87983u, 0x5Eu },
			{ "ADDRLIB_85790+0x33A  -> ADDRLIB_1016586", 85790u, 0x33Au },
			{ "ADDRLIB_85795+0x126  -> ADDRLIB_1016586", 85795u, 0x126u },
			{ "ADDRLIB_85812+0xF5   -> ADDRLIB_1016586", 85812u, 0xF5u },
			{ "ADDRLIB_84595+0x39B  -> ADDRLIB_1016586", 84595u, 0x39Bu },
			{ "ADDRLIB_84600+0x293  -> ADDRLIB_1016586", 84600u, 0x293u },
			{ "ADDRLIB_84663+0x327  -> ADDRLIB_1016586", 84663u, 0x327u },
			{ "ADDRLIB_89298+0x1C6E -> ADDRLIB_1016586", 89298u, 0x1C6Eu },
			{ "ADDRLIB_89365+0x241  -> ADDRLIB_1016586", 89365u, 0x241u },
			{ "ADDRLIB_109132+0x196 -> ADDRLIB_1016586", 109132u, 0x196u },
		} };

		inline constexpr std::uint32_t kHasMgefKwCallerID    = 65299u;  // RVA 0xBF30B0
		inline constexpr std::size_t   kHasMgefKwCallOffset  = 0x38u;   // E8 -> 96671
		inline constexpr std::uint32_t kHasMgefKwTargetID    = 96671u;  // RVA 0x1761100

		inline constexpr std::uint32_t kWornHasKwCallerID    = 65300u;  // RVA 0xBF3150
		inline constexpr std::size_t   kWornHasKwCall1Offset = 0x77u;   // E8 -> 63619
		inline constexpr std::size_t   kWornHasKwCall2Offset = 0x9Cu;   // E8 -> 63619
		inline constexpr std::uint32_t kWornHasKwTargetID    = 63619u;  // RVA 0xB6B750

		// Verified TESForm / BGSPerk / BGSEntryPointPerkEntry offsets (Starfield.exe 1.16.244.0)
		inline constexpr std::size_t  kTESFormIDOffset                   = 0x28u;
		inline constexpr std::size_t  kTESFormTypeOffset                 = 0x2Eu;
		inline constexpr std::uint8_t kFormTypeENCH                      = 0x1Bu;  // 27 = EnchantmentItem
		inline constexpr std::uint8_t kFormTypeSPEL                      = 0x1Cu;  // 28 = SpellItem

		inline constexpr std::size_t  kBGSPerkFlagsOffset                = 0x63u;
		inline constexpr std::uint8_t kBGSPerkFlagCrew                   = 0x08u;
		inline constexpr std::size_t  kBGSPerkRankDataBeginOffset        = 0x88u;
		inline constexpr std::size_t  kBGSPerkRankDataEndOffset          = 0x90u;
		inline constexpr std::size_t  kBGSPerkRankStride                 = 0x68u;
		inline constexpr std::size_t  kBGSPerkRankEntriesSizeOffset      = 0x18u;
		inline constexpr std::size_t  kBGSPerkRankEntriesDataOffset      = 0x20u;
		inline constexpr std::size_t  kVfuncPerkEntryGetTypeOffset       = 0x20u;  // slot 4
		inline constexpr std::uint32_t kPerkEntryTypeEntryPoint          = 2u;
		inline constexpr std::size_t  kBGSEntryPointOffset               = 0x10u;  // uint8_t entryPoint
		inline constexpr std::uint8_t kEntryPointShipDamageMitigation    = 0xEFu;  // 239

		// Verified SpellItem offsets
		inline constexpr std::size_t kSpellItemDataOffset     = 0x1F8u;
		inline constexpr std::size_t kVfuncGetSpellTypeOffset = 0x410u;  // slot 0x82
		inline constexpr std::size_t kVfuncGetDataOffset      = 0x4D0u;  // slot 0x9A

		// MagicSystem::SpellType values verified from Starfield.esm SPIT + ADDRLIB_44534 / ADDRLIB_44582
		inline constexpr std::uint8_t kSpellTypeSpell       = 0x00u;
		inline constexpr std::uint8_t kSpellTypeDisease     = 0x01u;
		inline constexpr std::uint8_t kSpellTypePower       = 0x02u;
		inline constexpr std::uint8_t kSpellTypeLesserPower = 0x03u;
		inline constexpr std::uint8_t kSpellTypeAbility     = 0x04u;
		inline constexpr std::uint8_t kSpellTypePoison      = 0x05u;
		inline constexpr std::uint8_t kSpellTypeAddiction   = 0x0Au;

		// MagicSystem::CastingType values verified from Starfield.esm SPIT + ADDRLIB_44582
		inline constexpr std::uint8_t kCastingTypeConstantEffect = 0x00u;
		inline constexpr std::uint8_t kCastingTypeFireAndForget  = 0x01u;
		inline constexpr std::uint8_t kCastingTypeConcentration  = 0x02u;
	}

	struct PerkChangedEventLayout
	{
		void*         actor;        // +0x00
		void*         perk;         // +0x08 (BGSPerk*)
		std::uint32_t changeType;   // +0x10 (0 = Added, 1 = Removed)
		std::uint8_t  newRank;      // +0x14
		std::uint8_t  oldRank;      // +0x15
		std::uint8_t  isTransient;  // +0x16
		std::uint8_t  pad17;        // +0x17
	};
	static_assert(offsetof(PerkChangedEventLayout, actor) == 0x00);
	static_assert(offsetof(PerkChangedEventLayout, perk) == 0x08);
	static_assert(offsetof(PerkChangedEventLayout, changeType) == 0x10);
	static_assert(sizeof(PerkChangedEventLayout) == 0x18);

	struct SpellItemDataLayout
	{
		std::int32_t  costOverride;  // +0x00 (SpellItem + 0x1F8)
		std::uint32_t flags;         // +0x04 (SpellItem + 0x1FC)
		std::uint8_t  spellType;     // +0x08 (SpellItem + 0x200)
		std::uint8_t  pad09[3];      // +0x09
		float         chargeTime;    // +0x0C (SpellItem + 0x204)
		std::uint8_t  castingType;   // +0x10 (SpellItem + 0x208)
		std::uint8_t  delivery;      // +0x11 (SpellItem + 0x209)
		std::uint8_t  pad12[2];      // +0x12
		float         castDuration;  // +0x14 (SpellItem + 0x20C)
		float         range;         // +0x18 (SpellItem + 0x210)
		std::uint8_t  pad1C[4];      // +0x1C
		void*         castingPerk;   // +0x20 (SpellItem + 0x218)
	};
	static_assert(offsetof(SpellItemDataLayout, spellType) == 0x08);
	static_assert(offsetof(SpellItemDataLayout, castingType) == 0x10);
	static_assert(sizeof(SpellItemDataLayout) == 0x28);

	// Verified in ADDRLIB_119271:
	//   [rdi+0x00] -> TESObjectREFR* caster
	//   [rdi+0x10] -> uint32_t spellFormID
	struct TESSpellCastEventLayout
	{
		void*         caster;       // +0x00
		std::uint64_t unk08;        // +0x08
		std::uint32_t spellFormID;  // +0x10
		std::uint32_t pad14;        // +0x14
	};
	static_assert(offsetof(TESSpellCastEventLayout, caster) == 0x00);
	static_assert(offsetof(TESSpellCastEventLayout, spellFormID) == 0x10);

	// =========================================================================
	// 1. LOGGING (Documents\My Games\Starfield\SFSE\Logs\EquipGuard.log)
	// =========================================================================
	inline void InitLogger()
	{
		auto path = SFSE::log::log_directory();
		if (!path) {
			return;
		}
		std::error_code ec;
		std::filesystem::create_directories(*path, ec);
		*path /= "EquipGuard.log";

		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
		auto log  = std::make_shared<spdlog::logger>("global log", std::move(sink));

		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
	}

	// =========================================================================
	// 2. FORMAT-5 ADDRESS LIBRARY RESOLVER (Starfield 1.15.216+ / 1.16.244.0+)
	// =========================================================================
	class AddrLibFormat5
	{
	public:
		bool Load(const REL::Version a_runtimeVersion)
		{
			const auto exePathStr = REX::W32::GetProcPath(nullptr);
			if (exePathStr.empty()) {
				spdlog::error("AddrLib: failed to query Starfield executable path.");
				return false;
			}

			std::filesystem::path binPath{ exePathStr };
			binPath = binPath.parent_path() / "Data" / "SFSE" / "Plugins" /
			          std::format("versionlib-{}-{}-{}-{}.bin",
			              a_runtimeVersion.major(),
			              a_runtimeVersion.minor(),
			              a_runtimeVersion.patch(),
			              a_runtimeVersion.build());

			std::ifstream in(binPath, std::ios::binary | std::ios::ate);
			if (!in.is_open()) {
				spdlog::error("AddrLib: failed to open '{}'", binPath.string());
				return false;
			}

			const auto fileSize = static_cast<std::size_t>(in.tellg());
			if (fileSize < 96) {
				spdlog::error("AddrLib: file '{}' too small ({} bytes)", binPath.string(), fileSize);
				return false;
			}

			in.seekg(0, std::ios::beg);
			std::uint32_t hdr[24]{};
			in.read(reinterpret_cast<char*>(hdr), 96);
			if (!in) {
				spdlog::error("AddrLib: failed reading header of '{}'", binPath.string());
				return false;
			}

			const std::uint32_t format      = hdr[0];
			const std::uint32_t dataFormat  = hdr[22];
			const std::uint32_t offsetCount = hdr[23];
			if (format != 5 || dataFormat != 0) {
				spdlog::error("AddrLib: unsupported format={} dataFormat={} (expected format=5, dataFormat=0)", format, dataFormat);
				return false;
			}

			const std::size_t maxEntries = (fileSize - 96) / sizeof(std::uint32_t);
			const std::size_t count      = (offsetCount > 0 && offsetCount <= maxEntries) ? static_cast<std::size_t>(offsetCount) : maxEntries;

			_offsets.resize(count);
			in.read(reinterpret_cast<char*>(_offsets.data()), static_cast<std::streamsize>(count * sizeof(std::uint32_t)));
			if (!in) {
				spdlog::error("AddrLib: failed reading {} offset entries", count);
				_offsets.clear();
				return false;
			}

			_gameBase = REL::Module::get().base();
			spdlog::info("AddrLib: loaded '{}' ({} entries, base=0x{:X})", binPath.filename().string(), count, _gameBase);
			return true;
		}

		[[nodiscard]] std::uintptr_t Resolve(const std::uint32_t a_id) const noexcept
		{
			if (_gameBase == 0 || a_id >= _offsets.size() || _offsets[a_id] == 0) {
				return 0;
			}
			return _gameBase + static_cast<std::uintptr_t>(_offsets[a_id]);
		}

		[[nodiscard]] std::uintptr_t Base() const noexcept { return _gameBase; }

	private:
		std::uintptr_t             _gameBase{ 0 };
		std::vector<std::uint32_t> _offsets;
	};

	// =========================================================================
	// 3. CONFIGURATION (EquipGuard.ini via SimpleIni)
	// =========================================================================
	struct Config
	{
		bool          bEnabled{ true };
		// Layer 1 & 2 ([EquipFreezeFix])
		bool          bGuardSpaceshipPerkChanged{ true };
		bool          bCheckEntryPointEF{ true };
		bool          bCoalesceEquipPerkUpdates{ true };
		// Layer 4 ([UiActiveEffectCache], with backward-compatible [Layer4] fallback)
		bool          bEnableUiActiveEffectMemo{ true };
		std::uint32_t uUiActiveEffectCacheMs{ 100 };
		// Layer 3 ([Filters])
		bool          bFilterPassiveSpellTypes{ true };
		bool          bFilterConstantEffectSpells{ true };
		bool          bCoalesceDuplicateBursts{ true };
		std::uint32_t uBurstWindowMs{ 50 };
		// [Logging]
		bool          bVerboseLogging{ false };
		std::uint32_t uSummaryLogIntervalEvents{ 2500 };
		// [Diagnostics]
		bool          bProfileEquipMs{ false };
		bool          bHitchSampler{ false };
	};

	inline Config g_config{};

	struct Telemetry
	{
		// Layer 1
		std::atomic<std::uint64_t> skippedShipPerkChanged{ 0 };
		std::atomic<std::uint64_t> allowedCrewPerkChanged{ 0 };
		std::atomic<std::uint64_t> allowedNonCrewEntryPointEF{ 0 };
		std::atomic<std::uint64_t> coalescedShipPerkChanged{ 0 };
		std::atomic<bool>          loggedFirstShipSuppression{ false };
		std::atomic<std::uint64_t> lastShipSummaryLogMs{ 0 };

		// Layer 2
		std::atomic<std::uint64_t> equipTransactions{ 0 };
		std::atomic<std::uint64_t> coalescedOnPerkChanged{ 0 };
		std::atomic<std::uint64_t> flushedOnPerkChanged{ 0 };
		std::atomic<bool>          loggedFirstEquipCoalesce{ false };

		// Layer 3
		std::atomic<std::uint64_t> suppressedPassiveType{ 0 };
		std::atomic<std::uint64_t> suppressedConstantEffect{ 0 };
		std::atomic<std::uint64_t> suppressedBurstDuplicate{ 0 };
		std::atomic<std::uint64_t> allowedRealCasts{ 0 };
		std::atomic<bool>          loggedFirstSuppression{ false };
	};

	inline Telemetry g_stats{};

	// Layer 1 per-FormID Entry Point 0xEF cache
	inline std::unordered_map<std::uint32_t, bool> g_perkEntryPointEFCache{};
	inline std::mutex                              g_perkCacheMutex{};

	// Layer 2 thread_local task-queue drain transaction state (UAF-safe FormIDs)
	struct EquipTransactionState
	{
		std::int32_t                  depth{ 0 };
		std::array<std::uint32_t, 32> dirtyActorFormIDs{};
		std::size_t                   dirtyCount{ 0 };
		std::uint32_t                 coalescedCallsInTx{ 0 };
		std::uint32_t                 playerCoalescedCallsInTx{ 0 };
		bool                          hasDeferredShipEvent{ false };
		void*                         deferredSink{ nullptr };
		PerkChangedEventLayout        deferredEvent{};
		std::uint32_t                 deferredActorFormID{ 0u };
		std::uint32_t                 deferredPerkFormID{ 0u };
		bool                          deferredIsCrew{ false };
		bool                          deferredHasEntryPointEF{ false };
	};

	inline thread_local EquipTransactionState t_equipTx{};

	// Diagnostic QPC profiler state
	struct ProfilerStats
	{
		std::atomic<std::uint64_t> reapplyCalls{ 0 };
		std::atomic<std::uint32_t> reapplySlowLogged{ 0 };
		std::atomic<std::uint32_t> onPerkLinesLogged{ 0 };
		std::atomic<std::uint32_t> drainCoalescedLogged{ 0 };
		std::atomic<std::uint32_t> shipAllowedLogged{ 0 };
		std::atomic<std::uint32_t> shipAllowedSlowLogged{ 0 };
		std::atomic<std::uint32_t> shipSkippedPlayerLogged{ 0 };
		std::atomic<std::uint32_t> doEquipLinesLogged{ 0 };
		std::atomic<std::uint32_t> reapply101864Logged{ 0 };
	};

	inline ProfilerStats g_profStats{};

	inline std::mutex    g_playerOnPerkMutex{};
	inline std::uint64_t g_playerOnPerkCount{ 0 };
	inline std::uint64_t g_playerOnPerkCoalesced{ 0 };
	inline double        g_playerOnPerkTotalMs{ 0.0 };
	inline double        g_playerOnPerkMaxMs{ 0.0 };

	struct ThreadProfAccum
	{
		double        reapply101864Ms{ 0.0 };
		double        reapply101865Ms{ 0.0 };
		std::uint32_t reapply101865Count{ 0 };
		std::uint32_t onPerkCount{ 0 };
		double        onPerkMs{ 0.0 };
		std::uint32_t shipAllowedCount{ 0 };
		double        shipAllowedMs{ 0.0 };
		std::uint32_t shipSkippedCount{ 0 };
	};

	inline thread_local ThreadProfAccum t_prof{};

	using RtlCaptureStackBackTraceFn = std::uint16_t (*)(std::uint32_t, std::uint32_t, void**, std::uint32_t*);
	inline double                     g_qpcTicksToMs{ 0.0 };
	inline std::int64_t               g_qpcFreqHz{ 0 };
	inline std::uintptr_t             g_gameBase{ 0 };
	inline std::size_t                g_gameModuleSize{ 0 };
	inline std::uintptr_t             g_gameTextStart{ 0 };
	inline std::uintptr_t             g_gameTextEnd{ 0 };
	inline RtlCaptureStackBackTraceFn g_rtlCaptureStackBackTrace{ nullptr };

	// Layer 3 burst ring buffer
	struct BurstEntry
	{
		std::uintptr_t casterPtr{ 0 };
		std::uint32_t  spellFormID{ 0 };
		std::uint64_t  timestampMs{ 0 };
	};

	inline constexpr std::size_t                  kBurstRingSize = 32;
	inline std::array<BurstEntry, kBurstRingSize> g_burstRing{};
	inline std::size_t                            g_burstCursor = 0;
	inline std::mutex                             g_burstMutex{};

	// Layer 4: Global equip/drain invalidation epoch + scoped condition memoization tables + burst cache
	inline std::atomic<std::uint64_t> g_equipEpoch{ 1u };

	[[nodiscard]] inline std::size_t MixHash64(std::uint64_t a_x) noexcept
	{
		a_x ^= a_x >> 30;
		a_x *= 0xBF58476D1CE4E5B9ull;
		a_x ^= a_x >> 27;
		a_x *= 0x94D049BB133111EBull;
		a_x ^= a_x >> 31;
		return static_cast<std::size_t>(a_x);
	}

	inline constexpr std::size_t kLayer4TableCapacity = 512u;
	inline constexpr std::size_t kLayer4TableMask     = kLayer4TableCapacity - 1u;
	inline constexpr std::size_t kLayer4TableMaxLoad  = 358u;  // ~70% of 512

	struct MgefKwMemoSlot
	{
		std::uintptr_t magicTarget{ 0u };
		std::uintptr_t keyword{ 0u };
		std::uint32_t  generation{ 0u };
		std::uint8_t   result{ 0u };
	};

	struct MgefKwMemoTable
	{
		std::array<MgefKwMemoSlot, kLayer4TableCapacity> slots{};
		std::uint32_t                                    generation{ 1u };
		std::size_t                                      count{ 0u };

		void Clear() noexcept
		{
			count = 0u;
			if (++generation == 0u) {
				for (auto& s : slots) {
					s.generation = 0u;
				}
				generation = 1u;
			}
		}

		[[nodiscard]] bool Lookup(
			const std::uintptr_t a_magicTarget,
			const std::uintptr_t a_keyword,
			std::uint8_t&        a_outResult) const noexcept
		{
			const std::size_t start = MixHash64(a_magicTarget ^ (a_keyword * 0x9E3779B97F4A7C15ull)) & kLayer4TableMask;
			for (std::size_t step = 0u; step < kLayer4TableCapacity; ++step) {
				const auto& slot = slots[(start + step) & kLayer4TableMask];
				if (slot.generation != generation) {
					return false;
				}
				if (slot.magicTarget == a_magicTarget && slot.keyword == a_keyword) {
					a_outResult = slot.result;
					return true;
				}
			}
			return false;
		}

		void Insert(
			const std::uintptr_t a_magicTarget,
			const std::uintptr_t a_keyword,
			const std::uint8_t   a_result) noexcept
		{
			if (count >= kLayer4TableMaxLoad) {
				return;
			}
			const std::size_t start = MixHash64(a_magicTarget ^ (a_keyword * 0x9E3779B97F4A7C15ull)) & kLayer4TableMask;
			for (std::size_t step = 0u; step < kLayer4TableCapacity; ++step) {
				auto& slot = slots[(start + step) & kLayer4TableMask];
				if (slot.generation != generation) {
					slot.magicTarget = a_magicTarget;
					slot.keyword     = a_keyword;
					slot.generation  = generation;
					slot.result      = a_result;
					++count;
					return;
				}
				if (slot.magicTarget == a_magicTarget && slot.keyword == a_keyword) {
					slot.result = a_result;
					return;
				}
			}
		}
	};

	struct WornKwMemoSlot
	{
		std::uintptr_t actor{ 0u };
		std::uintptr_t keyword{ 0u };
		std::uint64_t  filterPtr{ 0u };
		std::uint32_t  generation{ 0u };
		std::int32_t   result{ 0 };
		std::uint8_t   flag1{ 0u };
		std::uint8_t   flag2{ 0u };
	};

	struct WornKwMemoTable
	{
		std::array<WornKwMemoSlot, kLayer4TableCapacity> slots{};
		std::uint32_t                                    generation{ 1u };
		std::size_t                                      count{ 0u };

		void Clear() noexcept
		{
			count = 0u;
			if (++generation == 0u) {
				for (auto& s : slots) {
					s.generation = 0u;
				}
				generation = 1u;
			}
		}

		[[nodiscard]] static std::size_t HashKey(
			const std::uintptr_t a_actor,
			const std::uintptr_t a_keyword,
			const std::uint8_t   a_flag1,
			const std::uint8_t   a_flag2,
			const std::uint64_t  a_filterPtr) noexcept
		{
			const std::uint64_t h =
				a_actor ^
				(a_keyword * 0x9E3779B97F4A7C15ull) ^
				(a_filterPtr * 0x517CC1B727220A95ull) ^
				(static_cast<std::uint64_t>(a_flag1) << 1) ^
				(static_cast<std::uint64_t>(a_flag2) << 9);
			return MixHash64(h) & kLayer4TableMask;
		}

		[[nodiscard]] bool Lookup(
			const std::uintptr_t a_actor,
			const std::uintptr_t a_keyword,
			const std::uint8_t   a_flag1,
			const std::uint8_t   a_flag2,
			const std::uint64_t  a_filterPtr,
			std::int32_t&        a_outResult) const noexcept
		{
			const std::size_t start = HashKey(a_actor, a_keyword, a_flag1, a_flag2, a_filterPtr);
			for (std::size_t step = 0u; step < kLayer4TableCapacity; ++step) {
				const auto& slot = slots[(start + step) & kLayer4TableMask];
				if (slot.generation != generation) {
					return false;
				}
				if (slot.actor == a_actor &&
					slot.keyword == a_keyword &&
					slot.flag1 == a_flag1 &&
					slot.flag2 == a_flag2 &&
					slot.filterPtr == a_filterPtr) {
					a_outResult = slot.result;
					return true;
				}
			}
			return false;
		}

		void Insert(
			const std::uintptr_t a_actor,
			const std::uintptr_t a_keyword,
			const std::uint8_t   a_flag1,
			const std::uint8_t   a_flag2,
			const std::uint64_t  a_filterPtr,
			const std::int32_t   a_result) noexcept
		{
			if (count >= kLayer4TableMaxLoad) {
				return;
			}
			const std::size_t start = HashKey(a_actor, a_keyword, a_flag1, a_flag2, a_filterPtr);
			for (std::size_t step = 0u; step < kLayer4TableCapacity; ++step) {
				auto& slot = slots[(start + step) & kLayer4TableMask];
				if (slot.generation != generation) {
					slot.actor      = a_actor;
					slot.keyword    = a_keyword;
					slot.filterPtr  = a_filterPtr;
					slot.generation = generation;
					slot.result     = a_result;
					slot.flag1      = a_flag1;
					slot.flag2      = a_flag2;
					++count;
					return;
				}
				if (slot.actor == a_actor &&
					slot.keyword == a_keyword &&
					slot.flag1 == a_flag1 &&
					slot.flag2 == a_flag2 &&
					slot.filterPtr == a_filterPtr) {
					slot.result = a_result;
					return;
				}
			}
		}
	};

	struct UiBurstCacheEntry
	{
		std::uintptr_t actor{ 0u };
		std::uint64_t  epoch{ 0u };
		std::int64_t   qpcTimestamp{ 0 };
		float          result{ 0.0f };
		std::uint8_t   p2{ 0u };
		std::uint8_t   p3{ 0u };
		bool           valid{ false };
	};

	inline constexpr std::size_t kUiBurstCacheSize = 8u;

	struct Layer4ThreadState
	{
		std::int32_t                                 scopeDepth{ 0 };
		std::array<UiBurstCacheEntry, kUiBurstCacheSize> burstCache{};
		std::size_t                                  burstCursor{ 0u };
		std::uint64_t                                mgefHitsLocal{ 0u };
		std::uint64_t                                mgefMissesLocal{ 0u };
		std::uint64_t                                wornHitsLocal{ 0u };
		std::uint64_t                                wornMissesLocal{ 0u };
		MgefKwMemoTable                              mgefTable{};
		WornKwMemoTable                              wornTable{};
	};

	inline thread_local Layer4ThreadState t_layer4{};

	struct Layer4ProfTotals
	{
		std::uint64_t calls{ 0u };
		std::uint64_t execCalls{ 0u };
		std::uint64_t burstCacheHits{ 0u };
		double        totalMs{ 0.0 };
		double        maxMs{ 0.0 };
		std::uint64_t mgefHits{ 0u };
		std::uint64_t mgefMisses{ 0u };
		std::uint64_t wornHits{ 0u };
		std::uint64_t wornMisses{ 0u };
		bool          loggedFirstProof{ false };
	};

	inline std::mutex       g_layer4ProfMutex{};
	inline Layer4ProfTotals g_layer4Prof{};

	// Hook function pointer types
	using ReceivePerkChangedFn    = std::int32_t (*)(void* a_sink, const PerkChangedEventLayout* a_event);
	using TaskQueueDrainFn        = bool (*)(void* a_taskQueueHolder, float a_timeBudgetSeconds);
	using ReapplyArmorFn          = void (*)(const void* a_cmd);
	using OnPerkChangedFn         = void (*)(void* a_actor);
	using ReceiveEventFn          = std::int32_t (*)(void* a_sink, const TESSpellCastEventLayout* a_event);
	using GetFormByIDFn           = void* (*)(std::uint32_t a_formID);
	using DoEquipFn               = std::uint64_t (*)(void* a_ctx, void* a_invEntry, std::uint8_t a_flag);
	using Reapply101864Fn         = void (*)(void* a_actor);
	using UiActiveEffect1016586Fn = float (*)(void* a_actor, std::uint8_t a_p2, std::uint8_t a_p3);
	using HasMgefKwFn             = std::uint8_t (*)(void* a_magicTarget, void* a_keyword);
	using WornHasKwFn             = std::int32_t (*)(void* a_actor, void* a_keyword, std::uint8_t a_flag1, std::uint8_t a_flag2, std::uint64_t a_filterPtr);

	inline AddrLibFormat5 g_addrLib{};

	// Layer 1 resolved targets
	inline std::uintptr_t       g_shipPerkVtblAddr{ 0 };
	inline std::uintptr_t       g_expectedShipPerkReceiveAddr{ 0 };
	inline ReceivePerkChangedFn g_origReceivePerkChanged{ nullptr };

	// Layer 2 resolved targets
	inline std::uintptr_t   g_drainCaller1Addr{ 0 };
	inline std::uintptr_t   g_drainCaller2Addr{ 0 };
	inline std::uintptr_t   g_drainCaller3Addr{ 0 };
	inline std::uintptr_t   g_expectedTaskQueueDrainAddr{ 0 };
	inline std::uintptr_t   g_applyPerkAddr{ 0 };
	inline std::uintptr_t   g_removePerkAddr{ 0 };
	inline std::uintptr_t   g_expectedOnPerkChangedAddr{ 0 };
	inline TaskQueueDrainFn g_origTaskQueueDrain{ nullptr };
	inline OnPerkChangedFn  g_origOnPerkChanged{ nullptr };

	// Profiler resolved targets
	inline std::uintptr_t  g_doEquipCallerAddr{ 0 };
	inline std::uintptr_t  g_expectedDoEquipAddr{ 0 };
	inline std::uintptr_t  g_doUnequipCallerAddr{ 0 };
	inline std::uintptr_t  g_expectedDoUnequipAddr{ 0 };
	inline std::uintptr_t  g_reapplyCaller1Addr{ 0 };
	inline std::uintptr_t  g_reapplyCaller2Addr{ 0 };
	inline std::uintptr_t  g_expectedReapplyArmorAddr{ 0 };
	inline DoEquipFn       g_origDoEquip{ nullptr };
	inline DoEquipFn       g_origDoUnequip{ nullptr };
	inline Reapply101864Fn g_origReapply101864{ nullptr };
	inline ReapplyArmorFn  g_origReapplyArmor{ nullptr };

	// Layer 3 resolved targets
	inline std::uintptr_t g_vtblAddr{ 0 };
	inline std::uintptr_t g_expectedReceiveAddr{ 0 };
	inline ReceiveEventFn g_origReceiveEvent{ nullptr };
	inline GetFormByIDFn  g_getFormByID{ nullptr };

	// Layer 4 resolved targets
	inline std::uintptr_t                  g_expected1016586Addr{ 0 };
	inline std::array<std::uintptr_t, 12>  g_layer4CallerAddrs{};
	inline std::uintptr_t                  g_hasMgefKwCallerAddr{ 0 };
	inline std::uintptr_t                  g_expectedHasMgefKwAddr{ 0 };
	inline std::uintptr_t                  g_wornHasKwCallerAddr{ 0 };
	inline std::uintptr_t                  g_expectedWornHasKwAddr{ 0 };
	inline UiActiveEffect1016586Fn         g_orig1016586{ nullptr };
	inline HasMgefKwFn                     g_origHasMgefKw{ nullptr };
	inline WornHasKwFn                     g_origWornHasKw{ nullptr };

	inline std::atomic<bool> g_hooksInstalled{ false };

	// Diagnostic equip-window main-thread hitch sampler state
	inline std::atomic<DWORD>         g_mainThreadId{ 0u };
	inline std::atomic<std::uint64_t> g_lastMainHeartbeatMs{ 0u };
	inline std::atomic<std::uint64_t> g_lastPlayerEquipMs{ 0u };
	inline std::atomic<bool>          g_samplerStop{ false };
	inline std::atomic<bool>          g_samplerStarted{ false };

	[[nodiscard]] inline std::filesystem::path GetIniPath()
	{
		const auto exePathStr = REX::W32::GetProcPath(nullptr);
		if (exePathStr.empty()) {
			return std::filesystem::path{ L"Data\\SFSE\\Plugins\\EquipGuard.ini" };
		}
		return std::filesystem::path{ exePathStr }.parent_path() / "Data" / "SFSE" / "Plugins" / "EquipGuard.ini";
	}

	inline void WriteDefaultIni(const std::filesystem::path& a_path)
	{
		std::error_code ec;
		std::filesystem::create_directories(a_path.parent_path(), ec);
		std::ofstream out(a_path, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) {
			spdlog::warn("Config: failed to write default INI to '{}'", a_path.string());
			return;
		}

		out << "# EquipGuard v1.0.0 Configuration\r\n"
			<< "# Auto-generated default configuration. Edit and restart Starfield to apply changes.\r\n\r\n"
			<< "[General]\r\n"
			<< "bEnabled = true\r\n\r\n"
			<< "[EquipFreezeFix]\r\n"
			<< "# Layer 1: Skip SpaceshipEventHandler::ReceiveEvent(PerkChanged::Event) for non-crew perks\r\n"
			<< "# that do not modify ship stats. Eliminates 28+ redundant ship/crew ability teardowns per gear swap.\r\n"
			<< "bGuardSpaceshipPerkChanged = true\r\n\r\n"
			<< "# Layer 1 universal safety check: scan & cache BGSPerk::perkEntries once per FormID for\r\n"
			<< "# Entry Point 0xEF (239, ship system damage mitigation) so modded non-crew ship perks still pass through.\r\n"
			<< "bCheckEntryPointEF = true\r\n\r\n"
			<< "# Layer 2: Coalesce Actor::OnPerkChanged (resistance & ActiveEffect CheckResistance rebuilds)\r\n"
			<< "# across main-thread task-queue drain passes (ADDRLIB_99961) via UAF-safe FormID flushing at drain exit.\r\n"
			<< "bCoalesceEquipPerkUpdates = true\r\n\r\n"
			<< "[UiActiveEffectCache]\r\n"
			<< "# Layer 4: Zero-staleness scoped memoization of HasMagicEffectKeyword (ADDRLIB_96671) and\r\n"
			<< "# WornHasKeyword (ADDRLIB_63619) inside UI/HUD ActiveEffect projection (ADDRLIB_1016586),\r\n"
			<< "# eliminating O(N_ActiveEffects^2 * N_Perks) main-thread freezes when swapping gear in Inventory.\r\n"
			<< "bEnableUiActiveEffectMemo = true\r\n\r\n"
			<< "# Short-window burst result cache (ms, clamped 0..1000; 0 disables burst cache while keeping scoped memo).\r\n"
			<< "# Invalidated immediately on any DoEquip, DoUnequip, TaskQueueDrain flush, or direct OnPerkChanged.\r\n"
			<< "uUiActiveEffectCacheMs = 100\r\n\r\n"
			<< "[Filters]\r\n"
			<< "# Layer 3: Suppress Papyrus OnSpellCast dispatch for passive SpellItem types:\r\n"
			<< "# Ability (0x04), Disease / Weather Hazard (0x01), and Addiction (0x0A).\r\n"
			<< "bFilterPassiveSpellTypes = true\r\n\r\n"
			<< "# Layer 3: Suppress Papyrus OnSpellCast dispatch for Constant Effect (castingType == 0x00) SpellItems.\r\n"
			<< "# Catches passive ship/crew/cloak abilities authored as Spell (0x00) + Constant Effect (0x00),\r\n"
			<< "# including vanilla CF05_abComSpike, CF06_abConductionGrid, and modded passive ship abilities.\r\n"
			<< "bFilterConstantEffectSpells = true\r\n\r\n"
			<< "# Layer 3: Coalesce duplicate active OnSpellCast dispatches for the identical (caster, spellFormID)\r\n"
			<< "# within uBurstWindowMs. Lets the first cast fire normally and drops same-frame duplicate spam.\r\n"
			<< "bCoalesceDuplicateBursts = true\r\n\r\n"
			<< "# Coalesce window in milliseconds (clamped 5..1000 when bCoalesceDuplicateBursts = true).\r\n"
			<< "uBurstWindowMs = 50\r\n\r\n"
			<< "[Logging]\r\n"
			<< "# Logs startup, resolved Address Library IDs, hook status, first suppression/coalesce proofs,\r\n"
			<< "# and periodic aggregate counts. Set true to log every suppressed/allowed event.\r\n"
			<< "bVerboseLogging = false\r\n"
			<< "uSummaryLogIntervalEvents = 2500\r\n\r\n"
			<< "[Diagnostics]\r\n"
			<< "# Diagnostic QPC micro-profiler for gear-swap main-thread stalls (default false;\r\n"
			<< "# when false, zero [PROF] lines are emitted and profiling timers are bypassed).\r\n"
			<< "bProfileEquipMs = false\r\n\r\n"
			<< "# Diagnostic equip-window main-thread hitch sampler (default false;\r\n"
			<< "# when false, no background sampler thread is spawned).\r\n"
			<< "bHitchSampler = false\r\n";

		spdlog::info("Config: auto-generated default INI at '{}'", a_path.string());
	}

	inline void LoadConfig()
	{
		const auto      iniPath = GetIniPath();
		std::error_code ec;
		if (!std::filesystem::exists(iniPath, ec)) {
			WriteDefaultIni(iniPath);
		}

		CSimpleIniA ini;
		ini.SetUnicode();
		const SI_Error rc = ini.LoadFile(iniPath.c_str());
		if (rc < 0) {
			spdlog::warn("Config: could not parse '{}' (SI_Error={}); using built-in safe defaults.", iniPath.string(), static_cast<int>(rc));
		} else {
			g_config.bEnabled                   = ini.GetBoolValue("General", "bEnabled", true);
			g_config.bGuardSpaceshipPerkChanged = ini.GetBoolValue("EquipFreezeFix", "bGuardSpaceshipPerkChanged", true);
			g_config.bCheckEntryPointEF         = ini.GetBoolValue("EquipFreezeFix", "bCheckEntryPointEF", true);
			g_config.bCoalesceEquipPerkUpdates  = ini.GetBoolValue("EquipFreezeFix", "bCoalesceEquipPerkUpdates", true);

			// Prefer [UiActiveEffectCache], with backward-compatible fallback to legacy [Layer4]
			const bool hasUiMemoKey = (ini.GetValue("UiActiveEffectCache", "bEnableUiActiveEffectMemo", nullptr) != nullptr);
			g_config.bEnableUiActiveEffectMemo = hasUiMemoKey
				? ini.GetBoolValue("UiActiveEffectCache", "bEnableUiActiveEffectMemo", true)
				: ini.GetBoolValue("Layer4", "bEnableUiActiveEffectMemo", true);

			const bool hasUiCacheMsKey = (ini.GetValue("UiActiveEffectCache", "uUiActiveEffectCacheMs", nullptr) != nullptr);
			const long rawUiCacheMs    = hasUiCacheMsKey
				? ini.GetLongValue("UiActiveEffectCache", "uUiActiveEffectCacheMs", 100)
				: ini.GetLongValue("Layer4", "uUiActiveEffectCacheMs", 100);
			if (rawUiCacheMs < 0 || rawUiCacheMs > 1000) {
				g_config.uUiActiveEffectCacheMs = static_cast<std::uint32_t>(std::clamp<long>(rawUiCacheMs, 0, 1000));
				spdlog::warn("Config: clamped uUiActiveEffectCacheMs={} -> {}", rawUiCacheMs, g_config.uUiActiveEffectCacheMs);
			} else {
				g_config.uUiActiveEffectCacheMs = static_cast<std::uint32_t>(rawUiCacheMs);
			}

			g_config.bFilterPassiveSpellTypes    = ini.GetBoolValue("Filters", "bFilterPassiveSpellTypes", true);
			g_config.bFilterConstantEffectSpells = ini.GetBoolValue("Filters", "bFilterConstantEffectSpells", true);
			g_config.bCoalesceDuplicateBursts    = ini.GetBoolValue("Filters", "bCoalesceDuplicateBursts", true);

			const long rawWindow = ini.GetLongValue("Filters", "uBurstWindowMs", 50);
			if (rawWindow < 5 || rawWindow > 1000) {
				g_config.uBurstWindowMs = static_cast<std::uint32_t>(std::clamp<long>(rawWindow, 5, 1000));
				spdlog::warn("Config: clamped uBurstWindowMs={} -> {}", rawWindow, g_config.uBurstWindowMs);
			} else {
				g_config.uBurstWindowMs = static_cast<std::uint32_t>(rawWindow);
			}

			g_config.bVerboseLogging = ini.GetBoolValue("Logging", "bVerboseLogging", false);

			const bool hasDiagProfile = (ini.GetValue("Diagnostics", "bProfileEquipMs", nullptr) != nullptr);
			g_config.bProfileEquipMs  = hasDiagProfile
				? ini.GetBoolValue("Diagnostics", "bProfileEquipMs", false)
				: ini.GetBoolValue("Logging", "bProfileEquipMs", false);

			const bool hasDiagHitch       = (ini.GetValue("Diagnostics", "bHitchSampler", nullptr) != nullptr);
			const bool hasDiagHitchLegacy = (ini.GetValue("Diagnostics", "bSampleMainThreadHitches", nullptr) != nullptr);
			g_config.bHitchSampler        = hasDiagHitch
				? ini.GetBoolValue("Diagnostics", "bHitchSampler", false)
				: (hasDiagHitchLegacy
					? ini.GetBoolValue("Diagnostics", "bSampleMainThreadHitches", false)
					: ini.GetBoolValue("Logging", "bSampleMainThreadHitches", false));

			const long rawSummary = ini.GetLongValue("Logging", "uSummaryLogIntervalEvents", 2500);
			if (rawSummary <= 0) {
				g_config.uSummaryLogIntervalEvents = 0u;
			} else {
				const long clampedSummary          = std::clamp<long>(rawSummary, 50, 100000);
				g_config.uSummaryLogIntervalEvents = static_cast<std::uint32_t>(clampedSummary);
				if (clampedSummary != rawSummary) {
					spdlog::warn("Config: clamped uSummaryLogIntervalEvents={} -> {}", rawSummary, g_config.uSummaryLogIntervalEvents);
				}
			}

			spdlog::info("Config: loaded '{}'", iniPath.string());
		}

		spdlog::info(
			"Config [General/EquipFreezeFix] bEnabled={} bGuardSpaceshipPerkChanged={} bCheckEntryPointEF={} bCoalesceEquipPerkUpdates={}",
			g_config.bEnabled,
			g_config.bGuardSpaceshipPerkChanged,
			g_config.bCheckEntryPointEF,
			g_config.bCoalesceEquipPerkUpdates);
		spdlog::info(
			"Config [UiActiveEffectCache] bEnableUiActiveEffectMemo={} uUiActiveEffectCacheMs={}",
			g_config.bEnableUiActiveEffectMemo,
			g_config.uUiActiveEffectCacheMs);
		spdlog::info(
			"Config [Filters] bFilterPassiveSpellTypes={} bFilterConstantEffectSpells={} bCoalesceDuplicateBursts={} uBurstWindowMs={}",
			g_config.bFilterPassiveSpellTypes,
			g_config.bFilterConstantEffectSpells,
			g_config.bCoalesceDuplicateBursts,
			g_config.uBurstWindowMs);
		spdlog::info(
			"Config [Logging/Diagnostics] bVerboseLogging={} uSummaryLogIntervalEvents={} bProfileEquipMs={} bHitchSampler={}",
			g_config.bVerboseLogging,
			g_config.uSummaryLogIntervalEvents,
			g_config.bProfileEquipMs,
			g_config.bHitchSampler);
	}

	// =========================================================================
	// 4. SEH-GUARDED BINARY INSPECTORS & PROFILER HELPERS (POD-ONLY FOR /EHsc)
	// =========================================================================
	[[nodiscard]] inline std::size_t QueryModuleImageSizeSEH(const std::uintptr_t a_base) noexcept
	{
		if (a_base == 0u) {
			return 0u;
		}
		__try {
			const auto* dos = reinterpret_cast<const REX::W32::IMAGE_DOS_HEADER*>(a_base);
			if (dos->magic != 0x5A4Du || dos->lfanew <= 0 || dos->lfanew > 0x10000) {
				return 0u;
			}
			const auto* nt = reinterpret_cast<const REX::W32::IMAGE_NT_HEADERS64*>(
				a_base + static_cast<std::uintptr_t>(dos->lfanew));
			if (nt->signature != 0x00004550u) {
				return 0u;
			}
			return static_cast<std::size_t>(nt->optionalHeader.imageSize);
		} __except (1) {
			return 0u;
		}
	}

	[[nodiscard]] inline bool QueryModuleTextSectionSEH(
		const std::uintptr_t a_base,
		std::uintptr_t&      a_outTextStart,
		std::uintptr_t&      a_outTextEnd) noexcept
	{
		a_outTextStart = 0u;
		a_outTextEnd   = 0u;
		if (a_base == 0u) {
			return false;
		}
		__try {
			const auto* dos = reinterpret_cast<const ::IMAGE_DOS_HEADER*>(a_base);
			if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x10000) {
				return false;
			}
			const auto* nt = reinterpret_cast<const ::IMAGE_NT_HEADERS64*>(
				a_base + static_cast<std::uintptr_t>(dos->e_lfanew));
			if (nt->Signature != IMAGE_NT_SIGNATURE ||
				nt->FileHeader.NumberOfSections == 0u ||
				nt->FileHeader.NumberOfSections > 128u) {
				return false;
			}
			const ::IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
			for (std::uint16_t i = 0u; i < nt->FileHeader.NumberOfSections; ++i) {
				if (sec[i].Name[0] == '.' &&
					sec[i].Name[1] == 't' &&
					sec[i].Name[2] == 'e' &&
					sec[i].Name[3] == 'x' &&
					sec[i].Name[4] == 't' &&
					sec[i].Name[5] == '\0') {
					const std::size_t textSize = (sec[i].Misc.VirtualSize != 0u)
						? static_cast<std::size_t>(sec[i].Misc.VirtualSize)
						: static_cast<std::size_t>(sec[i].SizeOfRawData);
					if (textSize == 0u) {
						return false;
					}
					a_outTextStart = a_base + static_cast<std::uintptr_t>(sec[i].VirtualAddress);
					a_outTextEnd   = a_outTextStart + textSize;
					return true;
				}
			}
			return false;
		} __except (1) {
			a_outTextStart = 0u;
			a_outTextEnd   = 0u;
			return false;
		}
	}

	[[nodiscard]] inline std::uint16_t CaptureBacktraceSEH(
		const std::uint32_t a_skip,
		void**              a_frames,
		const std::uint32_t a_maxFrames) noexcept
	{
		if (g_rtlCaptureStackBackTrace == nullptr || a_frames == nullptr || a_maxFrames == 0u) {
			return 0u;
		}
		__try {
			return g_rtlCaptureStackBackTrace(a_skip, a_maxFrames, a_frames, nullptr);
		} __except (1) {
			return 0u;
		}
	}

	[[nodiscard]] inline std::size_t CopyStackQwordsSEH(
		const std::uintptr_t a_rsp,
		std::uintptr_t*      a_dst,
		const std::size_t    a_maxCount) noexcept
	{
		if (a_rsp < 0x10000u || a_dst == nullptr || a_maxCount == 0u) {
			return 0u;
		}
		std::size_t copied = 0u;
		__try {
			const auto* src = reinterpret_cast<const std::uintptr_t*>(a_rsp);
			for (; copied < a_maxCount; ++copied) {
				a_dst[copied] = src[copied];
			}
		} __except (1) {
			// Stop cleanly at committed stack boundary.
		}
		return copied;
	}

	[[nodiscard]] inline bool ReadActorFormID_SEH(const void* a_actor, std::uint32_t& a_outFormID) noexcept
	{
		if (a_actor == nullptr) {
			a_outFormID = 0u;
			return false;
		}
		__try {
			a_outFormID = *reinterpret_cast<const std::uint32_t*>(
				reinterpret_cast<std::uintptr_t>(a_actor) + Offsets::kTESFormIDOffset);
			return true;
		} __except (1) {
			a_outFormID = 0u;
			return false;
		}
	}

	[[nodiscard]] inline bool ReadReapplyCmd_SEH(
		const void*    a_cmd,
		std::uint32_t& a_outActorHandle,
		std::uint8_t&  a_outFormType) noexcept
	{
		if (a_cmd == nullptr) {
			a_outActorHandle = 0u;
			a_outFormType    = 0u;
			return false;
		}
		__try {
			const auto base  = reinterpret_cast<std::uintptr_t>(a_cmd);
			a_outActorHandle = *reinterpret_cast<const std::uint32_t*>(base + 0x00u);
			a_outFormType    = *reinterpret_cast<const std::uint8_t*>(base + 0x04u);
			return true;
		} __except (1) {
			a_outActorHandle = 0u;
			a_outFormType    = 0u;
			return false;
		}
	}

	[[nodiscard]] inline bool ReadEquipCallInfo_SEH(
		const void*       a_ctx,
		const std::size_t a_actorPtrOffset,
		const void*       a_invEntry,
		std::uint32_t&    a_outActorFormID,
		std::uint32_t&    a_outItemFormID,
		std::uint8_t&     a_outItemFormType) noexcept
	{
		a_outActorFormID  = 0u;
		a_outItemFormID   = 0u;
		a_outItemFormType = 0u;
		__try {
			if (a_ctx != nullptr) {
				const auto* actor = *reinterpret_cast<void* const*>(
					reinterpret_cast<std::uintptr_t>(a_ctx) + a_actorPtrOffset);
				if (actor != nullptr) {
					a_outActorFormID = *reinterpret_cast<const std::uint32_t*>(
						reinterpret_cast<std::uintptr_t>(actor) + Offsets::kTESFormIDOffset);
				}
			}
			if (a_invEntry != nullptr) {
				const auto* item = *reinterpret_cast<void* const*>(a_invEntry);
				if (item != nullptr) {
					const auto itemBase = reinterpret_cast<std::uintptr_t>(item);
					a_outItemFormID     = *reinterpret_cast<const std::uint32_t*>(itemBase + Offsets::kTESFormIDOffset);
					a_outItemFormType   = *reinterpret_cast<const std::uint8_t*>(itemBase + Offsets::kTESFormTypeOffset);
				}
			}
			return true;
		} __except (1) {
			return false;
		}
	}

	[[nodiscard]] inline std::int64_t QpcNow() noexcept
	{
		std::int64_t counter = 0;
		REX::W32::QueryPerformanceCounter(&counter);
		return counter;
	}

	[[nodiscard]] inline double QpcElapsedMs(const std::int64_t a_start, const std::int64_t a_end) noexcept
	{
		if (a_end <= a_start || g_qpcTicksToMs <= 0.0) {
			return 0.0;
		}
		return static_cast<double>(a_end - a_start) * g_qpcTicksToMs;
	}

	[[nodiscard]] inline bool TryClaimSlot(std::atomic<std::uint32_t>& a_counter, const std::uint32_t a_limit) noexcept
	{
		std::uint32_t cur = a_counter.load(std::memory_order_relaxed);
		while (cur < a_limit) {
			if (a_counter.compare_exchange_weak(cur, cur + 1u, std::memory_order_relaxed)) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] inline std::string FormatStarfieldBacktrace(const std::uint32_t a_maxFrames = 8u)
	{
		if (g_gameBase == 0u || g_gameModuleSize == 0u || g_rtlCaptureStackBackTrace == nullptr) {
			return "<unavailable>";
		}

		std::array<void*, 24> raw{};
		const auto            captured = CaptureBacktraceSEH(1u, raw.data(), static_cast<std::uint32_t>(raw.size()));
		if (captured == 0u) {
			return "<empty>";
		}

		std::string   out;
		std::uint32_t emitted = 0u;
		const auto    modEnd  = g_gameBase + g_gameModuleSize;
		for (std::uint16_t i = 0u; i < captured && emitted < a_maxFrames; ++i) {
			const auto addr = reinterpret_cast<std::uintptr_t>(raw[i]);
			if (addr >= g_gameBase && addr < modEnd) {
				if (!out.empty()) {
					out += " <- ";
				}
				out += std::format("+0x{:X}", addr - g_gameBase);
				++emitted;
			}
		}

		return out.empty() ? std::string{ "<no-exe-frames>" } : out;
	}

	inline void InitProfilerSupport(const std::uintptr_t a_gameBase)
	{
		(void)REX::W32::QueryPerformanceFrequency(&g_qpcFreqHz);
		g_qpcTicksToMs = (g_qpcFreqHz > 0) ? (1000.0 / static_cast<double>(g_qpcFreqHz)) : 0.0;

		if (!g_config.bProfileEquipMs && !g_config.bHitchSampler) {
			return;
		}

		g_gameBase       = a_gameBase;
		g_gameModuleSize = QueryModuleImageSizeSEH(a_gameBase);
		(void)QueryModuleTextSectionSEH(a_gameBase, g_gameTextStart, g_gameTextEnd);

		auto* k32 = REX::W32::GetModuleHandleA("kernel32.dll");
		void* sym = (k32 != nullptr) ? REX::W32::GetProcAddress(k32, "RtlCaptureStackBackTrace") : nullptr;
		if (sym == nullptr) {
			auto* ntdll = REX::W32::GetModuleHandleA("ntdll.dll");
			sym         = (ntdll != nullptr) ? REX::W32::GetProcAddress(ntdll, "RtlCaptureStackBackTrace") : nullptr;
		}
		g_rtlCaptureStackBackTrace = reinterpret_cast<RtlCaptureStackBackTraceFn>(sym);

		spdlog::info(
			"Diagnostics support initialized | qpcFreqHz={} exeRange=[0x{:X}..0x{:X}) textRange=[0x{:X}..0x{:X}) size=0x{:X} backtraceApi={}",
			g_qpcFreqHz,
			g_gameBase,
			g_gameBase + g_gameModuleSize,
			g_gameTextStart,
			g_gameTextEnd,
			g_gameModuleSize,
			g_rtlCaptureStackBackTrace != nullptr);
	}

	inline void RecordPlayerOnPerkSample(const double a_ms, const bool a_coalesced)
	{
		std::uint64_t count     = 0u;
		std::uint64_t coalesced = 0u;
		double        totalMs   = 0.0;
		double        maxMs     = 0.0;
		{
			std::scoped_lock lk(g_playerOnPerkMutex);
			++g_playerOnPerkCount;
			if (a_coalesced) {
				++g_playerOnPerkCoalesced;
			} else {
				g_playerOnPerkTotalMs += a_ms;
				if (a_ms > g_playerOnPerkMaxMs) {
					g_playerOnPerkMaxMs = a_ms;
				}
			}
			count     = g_playerOnPerkCount;
			coalesced = g_playerOnPerkCoalesced;
			totalMs   = g_playerOnPerkTotalMs;
			maxMs     = g_playerOnPerkMaxMs;
		}

		if ((count % 25u) == 0u) {
			const auto   executed = count - coalesced;
			const double avgMs    = (executed > 0u) ? (totalMs / static_cast<double>(executed)) : 0.0;
			spdlog::info(
				"[PROF] 101223 OnPerkChanged PlayerSummary | count={} coalesced={} totalMs={:.2f} maxMs={:.2f} avgMs={:.2f}",
				count,
				coalesced,
				totalMs,
				maxMs,
				avgMs);
		}
	}

	[[nodiscard]] inline bool ReadPerkHeaderSEH(
		const void*    a_perk,
		std::uint32_t& a_outFormID,
		bool&          a_outIsCrewPerk) noexcept
	{
		__try {
			const auto base  = reinterpret_cast<std::uintptr_t>(a_perk);
			a_outFormID      = *reinterpret_cast<const std::uint32_t*>(base + Offsets::kTESFormIDOffset);
			const auto flags = *reinterpret_cast<const std::uint8_t*>(base + Offsets::kBGSPerkFlagsOffset);
			a_outIsCrewPerk  = (flags & Offsets::kBGSPerkFlagCrew) != 0u;
			return true;
		} __except (1) {
			return false;
		}
	}

	[[nodiscard]] inline bool ScanPerkForEntryPointEF_SEH(
		const void* a_perk,
		bool&       a_outHasEntryPointEF) noexcept
	{
		__try {
			const auto base      = reinterpret_cast<std::uintptr_t>(a_perk);
			const auto rankBegin = *reinterpret_cast<const std::uintptr_t*>(base + Offsets::kBGSPerkRankDataBeginOffset);
			const auto rankEnd   = *reinterpret_cast<const std::uintptr_t*>(base + Offsets::kBGSPerkRankDataEndOffset);

			if (rankBegin == 0 || rankEnd <= rankBegin) {
				a_outHasEntryPointEF = false;
				return true;
			}

			const std::uintptr_t span = rankEnd - rankBegin;
			if ((span % Offsets::kBGSPerkRankStride) != 0 || (span / Offsets::kBGSPerkRankStride) > 256u) {
				return false;
			}

			for (std::uintptr_t rank = rankBegin; rank < rankEnd; rank += Offsets::kBGSPerkRankStride) {
				const auto count = *reinterpret_cast<const std::uint32_t*>(rank + Offsets::kBGSPerkRankEntriesSizeOffset);
				if (count == 0u) {
					continue;
				}
				if (count > 4096u) {
					return false;
				}

				const auto* entries = *reinterpret_cast<void* const* const*>(rank + Offsets::kBGSPerkRankEntriesDataOffset);
				if (entries == nullptr) {
					continue;
				}

				for (std::uint32_t i = 0; i < count; ++i) {
					const void* entry = entries[i];
					if (entry == nullptr) {
						continue;
					}

					const auto* vtbl = *reinterpret_cast<std::uintptr_t* const*>(entry);
					if (vtbl == nullptr) {
						continue;
					}

					using GetTypeFn    = std::uint32_t (*)(const void*);
					const auto getType = reinterpret_cast<GetTypeFn>(vtbl[Offsets::kVfuncPerkEntryGetTypeOffset / sizeof(std::uintptr_t)]);
					if (getType == nullptr) {
						continue;
					}

					if (getType(entry) == Offsets::kPerkEntryTypeEntryPoint) {
						const auto ep = *reinterpret_cast<const std::uint8_t*>(
							reinterpret_cast<std::uintptr_t>(entry) + Offsets::kBGSEntryPointOffset);
						if (ep == Offsets::kEntryPointShipDamageMitigation) {
							a_outHasEntryPointEF = true;
							return true;
						}
					}
				}
			}

			a_outHasEntryPointEF = false;
			return true;
		} __except (1) {
			return false;
		}
	}

	[[nodiscard]] inline bool ValidateRel32BranchSiteSEH(
		const std::uintptr_t a_siteAddr,
		const std::uint8_t   a_expectedOpcode,
		const std::uintptr_t a_expectedTarget,
		std::uint8_t&        a_outOpcode,
		std::uintptr_t&      a_outResolvedTarget) noexcept
	{
		__try {
			a_outOpcode         = *reinterpret_cast<const std::uint8_t*>(a_siteAddr);
			const auto disp     = *reinterpret_cast<const std::int32_t*>(a_siteAddr + 1);
			a_outResolvedTarget = static_cast<std::uintptr_t>(
				static_cast<std::intptr_t>(a_siteAddr + 5) + static_cast<std::intptr_t>(disp));
			return (a_outOpcode == a_expectedOpcode) && (a_outResolvedTarget == a_expectedTarget);
		} __except (1) {
			a_outOpcode         = 0u;
			a_outResolvedTarget = 0u;
			return false;
		}
	}

	[[nodiscard]] inline bool ReadSpellMetadataSEH(
		void*         a_spellForm,
		std::uint8_t& a_outFormType,
		std::uint8_t& a_outSpellType,
		std::uint8_t& a_outCastingType) noexcept
	{
		__try {
			const auto base = reinterpret_cast<std::uintptr_t>(a_spellForm);
			a_outFormType   = *reinterpret_cast<const std::uint8_t*>(base + Offsets::kTESFormTypeOffset);
			if (a_outFormType != Offsets::kFormTypeSPEL) {
				return true;
			}

			// Prefer virtual SpellItem::GetData() (vftable + 0x4D0, verified in Starfield 1.16.244.0 -> this + 0x1F8),
			// falling back to direct SpellItem + 0x1F8 only if vftable GetData returns null.
			const auto*                vtbl = *reinterpret_cast<std::uintptr_t* const*>(base);
			const SpellItemDataLayout* data = nullptr;
			if (vtbl != nullptr) {
				using GetDataFn    = const SpellItemDataLayout* (*)(const void*);
				const auto getData = reinterpret_cast<GetDataFn>(vtbl[Offsets::kVfuncGetDataOffset / sizeof(std::uintptr_t)]);
				if (getData != nullptr) {
					data = getData(a_spellForm);
				}
			}
			if (data == nullptr) {
				data = reinterpret_cast<const SpellItemDataLayout*>(base + Offsets::kSpellItemDataOffset);
			}

			a_outSpellType   = data->spellType;
			a_outCastingType = data->castingType;
			return true;
		} __except (1) {
			return false;
		}
	}

	// =========================================================================
	// 5. LAYER 1: CREW-PERK GUARD + CACHED ENTRY POINT 0xEF FALLBACK
	// =========================================================================
	[[nodiscard]] inline bool HasEntryPointEF_Cached(const void* a_perk, const std::uint32_t a_perkFormID)
	{
		if (a_perkFormID != 0u) {
			std::scoped_lock lk(g_perkCacheMutex);
			if (const auto it = g_perkEntryPointEFCache.find(a_perkFormID); it != g_perkEntryPointEFCache.end()) {
				return it->second;
			}
		}

		// Scan outside mutex so virtual GetType() never executes under lock.
		bool hasEF = false;
		if (!ScanPerkForEntryPointEF_SEH(a_perk, hasEF)) {
			// Fail-safe pass-through on unexpected layout or SEH fault; do not poison cache.
			return true;
		}

		if (a_perkFormID != 0u) {
			bool inserted = false;
			{
				std::scoped_lock lk(g_perkCacheMutex);
				auto [it, wasInserted] = g_perkEntryPointEFCache.emplace(a_perkFormID, hasEF);
				inserted               = wasInserted;
				hasEF                  = it->second;
			}
			if (inserted && hasEF) {
				spdlog::info(
					"Layer 1: non-crew perk 0x{:08X} contains Entry Point 0xEF (239); allowing ship stat rebuild.",
					a_perkFormID);
			}
		}

		return hasEF;
	}

	inline std::int32_t ReceivePerkChangedHook(void* a_sink, const PerkChangedEventLayout* a_event)
	{
		if (!g_config.bEnabled || !g_config.bGuardSpaceshipPerkChanged || a_event == nullptr || a_event->perk == nullptr) {
			return g_origReceivePerkChanged(a_sink, a_event);
		}

		std::uint32_t perkFormID = 0u;
		bool          isCrewPerk = false;
		if (!ReadPerkHeaderSEH(a_event->perk, perkFormID, isCrewPerk)) {
			return g_origReceivePerkChanged(a_sink, a_event);
		}

		bool hasEntryPointEF = false;
		bool shipRelevant    = isCrewPerk;
		if (isCrewPerk) {
			g_stats.allowedCrewPerkChanged.fetch_add(1, std::memory_order_relaxed);
		} else if (g_config.bCheckEntryPointEF && HasEntryPointEF_Cached(a_event->perk, perkFormID)) {
			g_stats.allowedNonCrewEntryPointEF.fetch_add(1, std::memory_order_relaxed);
			hasEntryPointEF = true;
			shipRelevant    = true;
		}

		std::uint32_t actorFormID = 0u;
		if (g_config.bProfileEquipMs || (g_config.bCoalesceEquipPerkUpdates && t_equipTx.depth > 0)) {
			(void)ReadActorFormID_SEH(a_event->actor, actorFormID);
		}

		if (!shipRelevant) {
			if (g_config.bProfileEquipMs) {
				++t_prof.shipSkippedCount;
				if (actorFormID == Offsets::kPlayerRefFormID && TryClaimSlot(g_profStats.shipSkippedPlayerLogged, 10u)) {
					const auto bt = FormatStarfieldBacktrace(8u);
					spdlog::info(
						"[PROF] 119815 ShipPerkSkipped | actor=0x{:08X} perk=0x{:08X} changeType={} depth={} tid={} backtrace={}",
						actorFormID,
						perkFormID,
						a_event->changeType,
						t_equipTx.depth,
						REX::W32::GetCurrentThreadId(),
						bt);
				}
			}

			const auto skipped  = g_stats.skippedShipPerkChanged.fetch_add(1, std::memory_order_relaxed) + 1;
			bool       expected = false;
			if (g_stats.loggedFirstShipSuppression.compare_exchange_strong(expected, true, std::memory_order_relaxed)) {
				spdlog::info(
					"Layer 1 first non-crew SpaceshipEventHandler::ReceiveEvent(PerkChanged) suppressed | perk=0x{:08X} changeType={} actor=0x{:X}",
					perkFormID,
					a_event->changeType,
					reinterpret_cast<std::uintptr_t>(a_event->actor));
			} else if (g_config.bVerboseLogging) {
				spdlog::info(
					"Layer 1 skipped non-crew PerkChanged | perk=0x{:08X} changeType={} actor=0x{:X}",
					perkFormID,
					a_event->changeType,
					reinterpret_cast<std::uintptr_t>(a_event->actor));
			}

			if (g_config.uSummaryLogIntervalEvents > 0u && (skipped % g_config.uSummaryLogIntervalEvents) == 0u) {
				constexpr std::uint64_t kLayer1SummaryCooldownMs = 10000u;
				const std::uint64_t     nowMs                    = ::GetTickCount64();
				std::uint64_t           lastMs                   = g_stats.lastShipSummaryLogMs.load(std::memory_order_relaxed);
				if ((lastMs == 0u || (nowMs >= lastMs && (nowMs - lastMs) >= kLayer1SummaryCooldownMs)) &&
					g_stats.lastShipSummaryLogMs.compare_exchange_strong(lastMs, nowMs, std::memory_order_relaxed)) {
					spdlog::info(
						"Layer 1 summary: skipped {} non-crew PerkChanged ship rebuilds (allowedCrew={}, allowedEntryPointEF={}, coalescedShip={}) | latestPerk=0x{:08X}",
						skipped,
						g_stats.allowedCrewPerkChanged.load(std::memory_order_relaxed),
						g_stats.allowedNonCrewEntryPointEF.load(std::memory_order_relaxed),
						g_stats.coalescedShipPerkChanged.load(std::memory_order_relaxed),
						perkFormID);
				}
			}
			return 0;  // BSEventNotifyControl::kContinue
		}

		// Ship-relevant perk (isCrewPerk || hasEntryPointEF):
		// If inside a Layer 2 task-queue drain transaction on this thread, defer and coalesce to drain exit.
		if (g_config.bCoalesceEquipPerkUpdates && t_equipTx.depth > 0) {
			t_equipTx.hasDeferredShipEvent    = true;
			t_equipTx.deferredSink            = a_sink;
			t_equipTx.deferredEvent           = *a_event;
			t_equipTx.deferredActorFormID     = actorFormID;
			t_equipTx.deferredPerkFormID      = perkFormID;
			t_equipTx.deferredIsCrew          = isCrewPerk;
			t_equipTx.deferredHasEntryPointEF = hasEntryPointEF;
			g_stats.coalescedShipPerkChanged.fetch_add(1, std::memory_order_relaxed);
			return 0;
		}

		if (!g_config.bProfileEquipMs) {
			return g_origReceivePerkChanged(a_sink, a_event);
		}

		const std::int64_t t0        = QpcNow();
		const std::int32_t ret       = g_origReceivePerkChanged(a_sink, a_event);
		const double       elapsedMs = QpcElapsedMs(t0, QpcNow());
		++t_prof.shipAllowedCount;
		t_prof.shipAllowedMs += elapsedMs;

		if (TryClaimSlot(g_profStats.shipAllowedLogged, 40u) ||
			(elapsedMs >= 5.0 && TryClaimSlot(g_profStats.shipAllowedSlowLogged, 100u))) {
			const auto bt = FormatStarfieldBacktrace(8u);
			spdlog::info(
				"[PROF] 119815 ShipPerkAllowed | actor=0x{:08X} perk=0x{:08X} changeType={} crew={} epEF={} depth={} tid={} ms={:.2f} backtrace={}",
				actorFormID,
				perkFormID,
				a_event->changeType,
				isCrewPerk,
				hasEntryPointEF,
				t_equipTx.depth,
				REX::W32::GetCurrentThreadId(),
				elapsedMs,
				bt);
		}

		return ret;
	}

	// =========================================================================
	// 6. LAYER 2: TASK-QUEUE DRAIN SCOPE COALESCER (ADDRLIB_99961 + ADDRLIB_101223)
	// =========================================================================
	class EquipTransactionScopeGuard
	{
	public:
		EquipTransactionScopeGuard() noexcept
		{
			++t_equipTx.depth;
		}

		~EquipTransactionScopeGuard()
		{
			const std::int32_t newDepth = --t_equipTx.depth;
			if (newDepth > 0) {
				return;
			}
			if (newDepth < 0) {
				t_equipTx.depth = 0;
			}

			// Idle-frame zero-overhead fast path: skip stack copy, QPC, and counters when nothing was queued.
			if (t_equipTx.dirtyCount == 0u && !t_equipTx.hasDeferredShipEvent) {
				return;
			}

			// Snapshot and clear thread_local state BEFORE invoking originals (re-entrancy safe).
			std::array<std::uint32_t, 32> localFormIDs{};
			const std::size_t             localDirtyCount   = t_equipTx.dirtyCount;
			const std::uint32_t           localCoalesced    = t_equipTx.coalescedCallsInTx;
			const std::uint32_t           localPlayerCalls  = t_equipTx.playerCoalescedCallsInTx;
			const bool                    localHasShipEvent = t_equipTx.hasDeferredShipEvent;
			void*                         localShipSink     = t_equipTx.deferredSink;
			PerkChangedEventLayout        localShipEvent    = t_equipTx.deferredEvent;
			const std::uint32_t           localShipActorID  = t_equipTx.deferredActorFormID;
			const std::uint32_t           localShipPerkID   = t_equipTx.deferredPerkFormID;
			const bool                    localShipIsCrew   = t_equipTx.deferredIsCrew;
			const bool                    localShipHasEF    = t_equipTx.deferredHasEntryPointEF;

			for (std::size_t i = 0; i < localDirtyCount; ++i) {
				localFormIDs[i] = t_equipTx.dirtyActorFormIDs[i];
			}

			t_equipTx.dirtyCount               = 0;
			t_equipTx.coalescedCallsInTx       = 0;
			t_equipTx.playerCoalescedCallsInTx = 0;
			t_equipTx.hasDeferredShipEvent     = false;
			t_equipTx.deferredSink             = nullptr;
			t_equipTx.deferredEvent            = PerkChangedEventLayout{};
			t_equipTx.deferredActorFormID      = 0u;
			t_equipTx.deferredPerkFormID       = 0u;
			t_equipTx.deferredIsCrew           = false;
			t_equipTx.deferredHasEntryPointEF  = false;

			const std::int64_t flushStart   = g_config.bProfileEquipMs ? QpcNow() : 0;
			std::uint32_t      flushedCount = 0u;

			if (g_origOnPerkChanged != nullptr && g_getFormByID != nullptr) {
				for (std::size_t i = 0; i < localDirtyCount; ++i) {
					const std::uint32_t formID = localFormIDs[i];
					if (formID == 0u) {
						continue;
					}
					void* actor = g_getFormByID(formID);
					if (actor == nullptr) {
						continue;  // Temporary actor destroyed mid-drain -> UAF prevented.
					}

					if (g_config.bProfileEquipMs) {
						const std::int64_t t0 = QpcNow();
						g_origOnPerkChanged(actor);
						const double elapsedMs = QpcElapsedMs(t0, QpcNow());
						t_prof.onPerkMs += elapsedMs;
						if (formID == Offsets::kPlayerRefFormID) {
							RecordPlayerOnPerkSample(elapsedMs, false);
						}
						if ((formID == Offsets::kPlayerRefFormID || elapsedMs >= 5.0) &&
							TryClaimSlot(g_profStats.onPerkLinesLogged, 60u)) {
							const auto bt = FormatStarfieldBacktrace(8u);
							spdlog::info(
								"[PROF] 101223 OnPerkChanged (flushed) | actor=0x{:08X} ms={:.2f} depth=0 coalesced=false tid={} backtrace={}",
								formID,
								elapsedMs,
								REX::W32::GetCurrentThreadId(),
								bt);
						}
					} else {
						g_origOnPerkChanged(actor);
					}
					++flushedCount;
					g_stats.flushedOnPerkChanged.fetch_add(1, std::memory_order_relaxed);
				}
			}

			if (g_config.bProfileEquipMs && localDirtyCount > 0u) {
				const double flushMs = QpcElapsedMs(flushStart, QpcNow());
				if ((localPlayerCalls >= 2u || localCoalesced >= 2u || flushMs >= 5.0) &&
					TryClaimSlot(g_profStats.drainCoalescedLogged, 100u)) {
					spdlog::info(
						"[PROF] TaskQueueDrain Coalesced | coalesced={} flushed={} flushMs={:.2f} uniqueActors={} playerCalls={} tid={}",
						localCoalesced,
						flushedCount,
						flushMs,
						localDirtyCount,
						localPlayerCalls,
						REX::W32::GetCurrentThreadId());
				}
			}

			if (localHasShipEvent && g_origReceivePerkChanged != nullptr) {
				if (localShipActorID != 0u && g_getFormByID != nullptr) {
					localShipEvent.actor = g_getFormByID(localShipActorID);
				}
				if (localShipPerkID != 0u && g_getFormByID != nullptr) {
					localShipEvent.perk = g_getFormByID(localShipPerkID);
				}
				if (localShipEvent.actor != nullptr && localShipEvent.perk != nullptr) {
					if (g_config.bProfileEquipMs) {
						const std::int64_t t0 = QpcNow();
						g_origReceivePerkChanged(localShipSink, &localShipEvent);
						const double elapsedMs = QpcElapsedMs(t0, QpcNow());
						++t_prof.shipAllowedCount;
						t_prof.shipAllowedMs += elapsedMs;
						if (TryClaimSlot(g_profStats.shipAllowedLogged, 40u) ||
							(elapsedMs >= 5.0 && TryClaimSlot(g_profStats.shipAllowedSlowLogged, 100u))) {
							const auto bt = FormatStarfieldBacktrace(8u);
							spdlog::info(
								"[PROF] 119815 ShipPerkAllowed (flushed) | actor=0x{:08X} perk=0x{:08X} changeType={} crew={} epEF={} depth=0 tid={} ms={:.2f} backtrace={}",
								localShipActorID,
								localShipPerkID,
								localShipEvent.changeType,
								localShipIsCrew,
								localShipHasEF,
								REX::W32::GetCurrentThreadId(),
								elapsedMs,
								bt);
						}
					} else {
						g_origReceivePerkChanged(localShipSink, &localShipEvent);
					}
				}
			}

			const auto txCount = g_stats.equipTransactions.fetch_add(1, std::memory_order_relaxed) + 1;
			g_equipEpoch.fetch_add(1, std::memory_order_release);

			if (localCoalesced > flushedCount || localHasShipEvent) {
				bool expected = false;
				if (g_stats.loggedFirstEquipCoalesce.compare_exchange_strong(expected, true, std::memory_order_relaxed)) {
					spdlog::info(
						"Layer 2 first task-queue drain coalesced | uniqueActors={} coalescedOnPerkChanged={} flushedOnPerkChanged={} deferredShipRebuild={}",
						localDirtyCount,
						localCoalesced,
						flushedCount,
						localHasShipEvent);
				} else if (g_config.bVerboseLogging) {
					spdlog::info(
						"Layer 2 task-queue drain #{} flushed | uniqueActors={} coalescedOnPerkChanged={} flushedOnPerkChanged={} deferredShipRebuild={}",
						txCount,
						localDirtyCount,
						localCoalesced,
						flushedCount,
						localHasShipEvent);
				}
			}

			if (g_config.uSummaryLogIntervalEvents > 0u && (txCount % g_config.uSummaryLogIntervalEvents) == 0u) {
				spdlog::info(
					"Layer 2 summary: {} non-empty drain transactions completed (coalescedOnPerkChanged={}, flushedOnPerkChanged={}, coalescedShip={})",
					txCount,
					g_stats.coalescedOnPerkChanged.load(std::memory_order_relaxed),
					g_stats.flushedOnPerkChanged.load(std::memory_order_relaxed),
					g_stats.coalescedShipPerkChanged.load(std::memory_order_relaxed));
			}
		}

		EquipTransactionScopeGuard(const EquipTransactionScopeGuard&)            = delete;
		EquipTransactionScopeGuard& operator=(const EquipTransactionScopeGuard&) = delete;
	};

	struct ExitHeartbeatGuard
	{
		bool active{ false };

		~ExitHeartbeatGuard()
		{
			if (active) {
				g_lastMainHeartbeatMs.store(::GetTickCount64(), std::memory_order_release);
			}
		}
	};

	inline bool TaskQueueDrainImpl(
		void*       a_taskQueueHolder,
		const float a_timeBudgetSeconds,
		const bool  a_isPrimaryMainSite)
	{
		bool trackHeartbeat = false;
		if (g_config.bHitchSampler) {
			const DWORD curTid = ::GetCurrentThreadId();
			if (a_isPrimaryMainSite && g_mainThreadId.load(std::memory_order_relaxed) == 0u) {
				DWORD expected = 0u;
				(void)g_mainThreadId.compare_exchange_strong(expected, curTid, std::memory_order_release, std::memory_order_relaxed);
			}
			trackHeartbeat = (curTid != 0u && curTid == g_mainThreadId.load(std::memory_order_relaxed));
			if (trackHeartbeat) {
				g_lastMainHeartbeatMs.store(::GetTickCount64(), std::memory_order_release);
			}
		}

		ExitHeartbeatGuard hbExit{ trackHeartbeat };

		if (!g_config.bEnabled || !g_config.bCoalesceEquipPerkUpdates) {
			return g_origTaskQueueDrain(a_taskQueueHolder, a_timeBudgetSeconds);
		}

		EquipTransactionScopeGuard guard;
		return g_origTaskQueueDrain(a_taskQueueHolder, a_timeBudgetSeconds);
	}

	inline bool TaskQueueDrainMainHook(void* a_taskQueueHolder, const float a_timeBudgetSeconds)
	{
		return TaskQueueDrainImpl(a_taskQueueHolder, a_timeBudgetSeconds, true);
	}

	inline bool TaskQueueDrainHook(void* a_taskQueueHolder, const float a_timeBudgetSeconds)
	{
		return TaskQueueDrainImpl(a_taskQueueHolder, a_timeBudgetSeconds, false);
	}

	inline void OnPerkChangedHook(void* a_actor)
	{
		const std::int32_t depthNow = t_equipTx.depth;
		if (g_config.bEnabled && g_config.bCoalesceEquipPerkUpdates && depthNow > 0 && a_actor != nullptr && g_getFormByID != nullptr) {
			std::uint32_t actorFormID = 0u;
			if (ReadActorFormID_SEH(a_actor, actorFormID) && actorFormID != 0u) {
				bool coalesced = false;
				for (std::size_t i = 0; i < t_equipTx.dirtyCount; ++i) {
					if (t_equipTx.dirtyActorFormIDs[i] == actorFormID) {
						coalesced = true;
						break;
					}
				}

				if (!coalesced && t_equipTx.dirtyCount < t_equipTx.dirtyActorFormIDs.size()) {
					t_equipTx.dirtyActorFormIDs[t_equipTx.dirtyCount++] = actorFormID;
					coalesced = true;
				}

				if (coalesced) {
					++t_equipTx.coalescedCallsInTx;
					if (actorFormID == Offsets::kPlayerRefFormID) {
						++t_equipTx.playerCoalescedCallsInTx;
					}
					g_stats.coalescedOnPerkChanged.fetch_add(1, std::memory_order_relaxed);

					if (g_config.bProfileEquipMs) {
						++t_prof.onPerkCount;
						if (actorFormID == Offsets::kPlayerRefFormID) {
							RecordPlayerOnPerkSample(0.0, true);
							if (TryClaimSlot(g_profStats.onPerkLinesLogged, 60u)) {
								const auto bt = FormatStarfieldBacktrace(8u);
								spdlog::info(
									"[PROF] 101223 OnPerkChanged | actor=0x{:08X} ms=0.00 depth={} coalesced=true tid={} backtrace={}",
									actorFormID,
									depthNow,
									REX::W32::GetCurrentThreadId(),
									bt);
							}
						}
					}
					return;
				}
			}
		}

		// Immediate execution (coalescer disabled, depth == 0, FormID == 0, or >32 unique actors overflow)
		g_equipEpoch.fetch_add(1, std::memory_order_release);
		if (!g_config.bProfileEquipMs) {
			g_origOnPerkChanged(a_actor);
			return;
		}

		std::uint32_t actorFormID = 0u;
		(void)ReadActorFormID_SEH(a_actor, actorFormID);

		const std::int64_t t0 = QpcNow();
		g_origOnPerkChanged(a_actor);
		const double elapsedMs = QpcElapsedMs(t0, QpcNow());

		++t_prof.onPerkCount;
		t_prof.onPerkMs += elapsedMs;

		if (actorFormID == Offsets::kPlayerRefFormID) {
			RecordPlayerOnPerkSample(elapsedMs, false);
		}

		if ((actorFormID == Offsets::kPlayerRefFormID || elapsedMs >= 5.0) &&
			TryClaimSlot(g_profStats.onPerkLinesLogged, 60u)) {
			const auto bt = FormatStarfieldBacktrace(8u);
			spdlog::info(
				"[PROF] 101223 OnPerkChanged | actor=0x{:08X} ms={:.2f} depth={} coalesced=false tid={} backtrace={}",
				actorFormID,
				elapsedMs,
				depthNow,
				REX::W32::GetCurrentThreadId(),
				bt);
		}
	}

	// =========================================================================
	// 6B. OUTER EQUIP PROFILER HOOKS (ACTIVE ONLY WHEN bProfileEquipMs = true)
	// =========================================================================
	inline std::uint64_t ProfileEquipOp(
		const char*        a_tag,
		const DoEquipFn    a_orig,
		const std::size_t  a_actorOffset,
		void*              a_ctx,
		void*              a_invEntry,
		const std::uint8_t a_flag)
	{
		g_equipEpoch.fetch_add(1, std::memory_order_release);

		if (!g_config.bProfileEquipMs && !g_config.bHitchSampler) {
			const std::uint64_t ret = a_orig(a_ctx, a_invEntry, a_flag);
			g_equipEpoch.fetch_add(1, std::memory_order_release);
			return ret;
		}

		std::uint32_t actorFormID  = 0u;
		std::uint32_t itemFormID   = 0u;
		std::uint8_t  itemFormType = 0u;
		(void)ReadEquipCallInfo_SEH(a_ctx, a_actorOffset, a_invEntry, actorFormID, itemFormID, itemFormType);

		const bool trackEquip = g_config.bHitchSampler && (actorFormID == Offsets::kPlayerRefFormID);
		if (trackEquip) {
			g_lastPlayerEquipMs.store(::GetTickCount64(), std::memory_order_release);
		}

		if (!g_config.bProfileEquipMs) {
			const std::uint64_t ret = a_orig(a_ctx, a_invEntry, a_flag);
			g_equipEpoch.fetch_add(1, std::memory_order_release);
			if (trackEquip) {
				g_lastPlayerEquipMs.store(::GetTickCount64(), std::memory_order_release);
			}
			return ret;
		}

		const ThreadProfAccum before = t_prof;
		const std::int64_t    t0     = QpcNow();
		const std::uint64_t   ret    = a_orig(a_ctx, a_invEntry, a_flag);
		const double          ms     = QpcElapsedMs(t0, QpcNow());
		g_equipEpoch.fetch_add(1, std::memory_order_release);

		if (trackEquip) {
			g_lastPlayerEquipMs.store(::GetTickCount64(), std::memory_order_release);
		}

		if ((actorFormID == Offsets::kPlayerRefFormID || ms >= 5.0) &&
			TryClaimSlot(g_profStats.doEquipLinesLogged, 100u)) {
			spdlog::info(
				"[PROF] {} | actor=0x{:08X} item=0x{:08X} type=0x{:02X} tid={} ms={:.2f} (101864_ms={:.2f}, 101865_cnt={} 101865_ms={:.2f}, onPerk_count={}, onPerk_ms={:.2f}, shipAllowed_count={}, shipAllowed_ms={:.2f}, shipSkipped={})",
				a_tag,
				actorFormID,
				itemFormID,
				itemFormType,
				REX::W32::GetCurrentThreadId(),
				ms,
				t_prof.reapply101864Ms - before.reapply101864Ms,
				t_prof.reapply101865Count - before.reapply101865Count,
				t_prof.reapply101865Ms - before.reapply101865Ms,
				t_prof.onPerkCount - before.onPerkCount,
				t_prof.onPerkMs - before.onPerkMs,
				t_prof.shipAllowedCount - before.shipAllowedCount,
				t_prof.shipAllowedMs - before.shipAllowedMs,
				t_prof.shipSkippedCount - before.shipSkippedCount);
		}

		return ret;
	}

	inline std::uint64_t DoEquipHook(void* a_ctx, void* a_invEntry, const std::uint8_t a_flag)
	{
		return ProfileEquipOp("DoEquip", g_origDoEquip, Offsets::kDoEquipCtxActorOffset, a_ctx, a_invEntry, a_flag);
	}

	inline std::uint64_t DoUnequipHook(void* a_ctx, void* a_invEntry, const std::uint8_t a_flag)
	{
		return ProfileEquipOp("DoUnequip", g_origDoUnequip, Offsets::kDoUnequipCtxActorOffset, a_ctx, a_invEntry, a_flag);
	}

	inline void Reapply101864Hook(void* a_actor)
	{
		std::uint32_t actorFormID = 0u;
		(void)ReadActorFormID_SEH(a_actor, actorFormID);

		const ThreadProfAccum before = t_prof;
		const std::int64_t    t0     = QpcNow();
		g_origReapply101864(a_actor);
		const double ms = QpcElapsedMs(t0, QpcNow());

		t_prof.reapply101864Ms += ms;

		if ((ms >= 5.0 || actorFormID == Offsets::kPlayerRefFormID) &&
			TryClaimSlot(g_profStats.reapply101864Logged, 40u)) {
			const auto bt = FormatStarfieldBacktrace(8u);
			spdlog::info(
				"[PROF] 101864 ReapplyDispatch | actor=0x{:08X} tid={} ms={:.2f} (101865_cnt={} 101865_ms={:.2f}) backtrace={}",
				actorFormID,
				REX::W32::GetCurrentThreadId(),
				ms,
				t_prof.reapply101865Count - before.reapply101865Count,
				t_prof.reapply101865Ms - before.reapply101865Ms,
				bt);
		}
	}

	inline void ReapplyArmorProfileHook(const void* a_cmd)
	{
		std::uint32_t actorHandle = 0u;
		std::uint8_t  formType    = 0u;
		(void)ReadReapplyCmd_SEH(a_cmd, actorHandle, formType);

		const std::int32_t depthBefore = t_equipTx.depth;
		const std::int64_t t0          = QpcNow();
		g_origReapplyArmor(a_cmd);
		const double elapsedMs = QpcElapsedMs(t0, QpcNow());

		t_prof.reapply101865Ms += elapsedMs;
		++t_prof.reapply101865Count;

		const auto callIdx = g_profStats.reapplyCalls.fetch_add(1, std::memory_order_relaxed) + 1;
		if (callIdx <= 5u || (elapsedMs >= 5.0 && TryClaimSlot(g_profStats.reapplySlowLogged, 100u))) {
			const auto bt = FormatStarfieldBacktrace(8u);
			spdlog::info(
				"[PROF] 101865 ReapplyArmor | ms={:.2f} depth={} handle=0x{:08X} formType=0x{:02X} tid={} backtrace={}",
				elapsedMs,
				depthBefore,
				actorHandle,
				formType,
				REX::W32::GetCurrentThreadId(),
				bt);
		}
	}

	// =========================================================================
	// 6C. EQUIP-WINDOW MAIN-THREAD HITCH SAMPLER (ACTIVE WHEN bHitchSampler = true)
	// =========================================================================
	[[nodiscard]] inline bool IsExecutableAddress(const std::uintptr_t a_addr) noexcept
	{
		if (a_addr < 0x10000u) {
			return false;
		}
		MEMORY_BASIC_INFORMATION mbi{};
		if (::VirtualQuery(reinterpret_cast<LPCVOID>(a_addr), &mbi, sizeof(mbi)) == 0u) {
			return false;
		}
		if (mbi.State != MEM_COMMIT) {
			return false;
		}
		if ((mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u) {
			return false;
		}
		const DWORD baseProtect = mbi.Protect & 0xFFu;
		return baseProtect == PAGE_EXECUTE ||
		       baseProtect == PAGE_EXECUTE_READ ||
		       baseProtect == PAGE_EXECUTE_READWRITE ||
		       baseProtect == PAGE_EXECUTE_WRITECOPY;
	}

	[[nodiscard]] inline bool IsWindowsSystemPath(const std::string_view a_path) noexcept
	{
		if (a_path.empty()) {
			return false;
		}
		std::array<char, 1024> norm{};
		const std::size_t      len = (std::min)(a_path.size(), norm.size() - 1u);
		for (std::size_t i = 0u; i < len; ++i) {
			char c = a_path[i];
			if (c == '/') {
				c = '\\';
			} else if (c >= 'A' && c <= 'Z') {
				c = static_cast<char>(c + ('a' - 'A'));
			}
			norm[i] = c;
		}
		const std::string_view sv(norm.data(), len);
		return sv.find("\\windows\\system32\\") != std::string_view::npos ||
		       sv.find("\\windows\\syswow64\\") != std::string_view::npos ||
		       sv.find("\\windows\\winsxs\\") != std::string_view::npos;
	}

	[[nodiscard]] inline std::string_view ExtractModuleBasename(const std::string_view a_path) noexcept
	{
		const std::size_t slash = a_path.find_last_of("\\/");
		return (slash != std::string_view::npos) ? a_path.substr(slash + 1u) : a_path;
	}

	[[nodiscard]] inline std::string FormatAddressWithModule(const std::uintptr_t a_addr)
	{
		if (g_gameBase != 0u && g_gameModuleSize != 0u &&
			a_addr >= g_gameBase && a_addr < (g_gameBase + g_gameModuleSize)) {
			return std::format("Starfield.exe+0x{:X}", a_addr - g_gameBase);
		}

		if (a_addr >= 0x10000u) {
			HMODULE hMod = nullptr;
			if (::GetModuleHandleExA(
					GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					reinterpret_cast<LPCSTR>(a_addr),
					&hMod) != FALSE &&
				hMod != nullptr) {
				char        pathBuf[1024]{};
				const DWORD len = ::GetModuleFileNameA(hMod, pathBuf, static_cast<DWORD>(sizeof(pathBuf) - 1u));
				if (len > 0u) {
					const std::string_view base = ExtractModuleBasename(std::string_view(pathBuf, len));
					return std::format("{}+0x{:X}", base, a_addr - reinterpret_cast<std::uintptr_t>(hMod));
				}
			}
		}

		return std::format("0x{:X}", a_addr);
	}

	[[nodiscard]] inline std::string FormatHitchStackPreview(
		const std::uintptr_t* a_rawStack,
		const std::size_t     a_count)
	{
		constexpr std::size_t kMaxPreviewFrames = 24u;
		std::size_t           emittedCount      = 0u;
		std::uintptr_t        lastAddr          = 0u;
		std::string           out;
		const std::uintptr_t  gameEnd           = g_gameBase + g_gameModuleSize;
		const bool            hasTextRange      = (g_gameTextStart != 0u && g_gameTextEnd > g_gameTextStart);

		for (std::size_t i = 0u; i < a_count && emittedCount < kMaxPreviewFrames; ++i) {
			const std::uintptr_t addr = a_rawStack[i];
			if (addr < 0x10000u) {
				continue;
			}

			// Deduplicate consecutive repeats while preserving recursive/looping call frames.
			if (emittedCount > 0u && addr == lastAddr) {
				continue;
			}

			if (g_gameBase != 0u && g_gameModuleSize != 0u && addr >= g_gameBase && addr < gameEnd) {
				const bool inText = hasTextRange
					? (addr >= g_gameTextStart && addr < g_gameTextEnd)
					: IsExecutableAddress(addr);
				if (!inText) {
					continue;
				}
				if (!out.empty()) {
					out += ", ";
				}
				out += std::format("Starfield.exe+0x{:X}", addr - g_gameBase);
				lastAddr = addr;
				++emittedCount;
			} else if (IsExecutableAddress(addr)) {
				HMODULE hMod = nullptr;
				if (::GetModuleHandleExA(
						GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
						reinterpret_cast<LPCSTR>(addr),
						&hMod) != FALSE &&
					hMod != nullptr) {
					char        pathBuf[1024]{};
					const DWORD len = ::GetModuleFileNameA(hMod, pathBuf, static_cast<DWORD>(sizeof(pathBuf) - 1u));
					if (len > 0u) {
						const std::string_view fullPath(pathBuf, len);
						if (!IsWindowsSystemPath(fullPath)) {
							if (!out.empty()) {
								out += ", ";
							}
							const std::string_view base = ExtractModuleBasename(fullPath);
							out += std::format("{}+0x{:X}", base, addr - reinterpret_cast<std::uintptr_t>(hMod));
							lastAddr = addr;
							++emittedCount;
						}
					}
				}
			}
		}

		return out;
	}

	inline void HitchSamplerThreadMain()
	{
		constexpr std::uint64_t kPollIntervalMs    = 50u;
		constexpr std::uint64_t kEquipWindowMs     = 10000u;
		constexpr std::uint64_t kStallThresholdMs  = 250u;
		constexpr std::uint64_t kSampleIntervalMs  = 100u;
		constexpr std::uint32_t kMaxHitchSamples   = 80u;

		HANDLE        hMain              = nullptr;
		bool          inStall            = false;
		std::uint64_t stallStartHbMs     = 0u;
		std::uint64_t maxObservedStallMs = 0u;
		std::uint32_t samplesInStall     = 0u;
		std::uint32_t totalSamplesLogged = 0u;
		std::uint64_t lastSampleMs       = 0u;

		while (!g_samplerStop.load(std::memory_order_acquire)) {
			std::this_thread::sleep_for(std::chrono::milliseconds(kPollIntervalMs));
			if (g_samplerStop.load(std::memory_order_acquire)) {
				break;
			}

			if (hMain == nullptr) {
				const DWORD mainTid = g_mainThreadId.load(std::memory_order_acquire);
				if (mainTid == 0u || mainTid == ::GetCurrentThreadId()) {
					continue;
				}
				hMain = ::OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, mainTid);
				if (hMain == nullptr) {
					spdlog::warn("HitchSampler: OpenThread(tid={}) failed (err={}); stopping sampler.", mainTid, ::GetLastError());
					break;
				}
				spdlog::info("HitchSampler: attached to main thread tid={}.", mainTid);
			}

			DWORD exitCode = 0u;
			if (::GetExitCodeThread(hMain, &exitCode) != FALSE && exitCode != STILL_ACTIVE) {
				break;
			}

			const std::uint64_t equipMs = g_lastPlayerEquipMs.load(std::memory_order_acquire);
			const std::uint64_t hbMs    = g_lastMainHeartbeatMs.load(std::memory_order_acquire);
			const std::uint64_t nowMs   = ::GetTickCount64();

			const bool mainAdvanced = (hbMs != 0u) && (hbMs != stallStartHbMs || nowMs < hbMs || (nowMs - hbMs) < kStallThresholdMs);
			if (inStall && mainAdvanced) {
				spdlog::info(
					"[HITCH] Main thread resumed (maxObservedStallMs={}, samples={})",
					maxObservedStallMs,
					samplesInStall);
				inStall            = false;
				stallStartHbMs     = 0u;
				maxObservedStallMs = 0u;
				samplesInStall     = 0u;
				lastSampleMs       = 0u;
			}

			const bool inEquipWindow = (equipMs != 0u && nowMs >= equipMs && (nowMs - equipMs) <= kEquipWindowMs);
			const bool isStalled     = (hbMs != 0u && nowMs >= hbMs && (nowMs - hbMs) >= kStallThresholdMs);

			if (isStalled && (inEquipWindow || inStall)) {
				const std::uint64_t stallMs    = nowMs - hbMs;
				const std::uint64_t equipAgeMs = (equipMs != 0u && nowMs >= equipMs) ? (nowMs - equipMs) : 0u;

				if (!inStall) {
					inStall            = true;
					stallStartHbMs     = hbMs;
					maxObservedStallMs = stallMs;
					samplesInStall     = 0u;
					lastSampleMs       = 0u;
				} else if (stallMs > maxObservedStallMs) {
					maxObservedStallMs = stallMs;
				}

				const bool dueForSample = (lastSampleMs == 0u) || (nowMs >= lastSampleMs && (nowMs - lastSampleMs) >= kSampleIntervalMs);
				if (inEquipWindow && dueForSample && totalSamplesLogged < kMaxHitchSamples && !g_samplerStop.load(std::memory_order_acquire)) {
					alignas(16) CONTEXT             ctx{};
					std::array<std::uintptr_t, 512> rawStack{};
					std::uintptr_t                  sampledRip   = 0u;
					std::uintptr_t                  sampledRsp   = 0u;
					std::size_t                     copiedQwords = 0u;
					bool                            gotCtx       = false;

					// CRITICAL: Strictly < 10 us suspend window -- zero allocations, zero locks, zero spdlog, zero GetModuleHandleEx!
					const DWORD prevSuspend = ::SuspendThread(hMain);
					if (prevSuspend != static_cast<DWORD>(-1)) {
						ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
						gotCtx           = (::GetThreadContext(hMain, &ctx) != FALSE);
						if (gotCtx) {
							sampledRip   = static_cast<std::uintptr_t>(ctx.Rip);
							sampledRsp   = static_cast<std::uintptr_t>(ctx.Rsp);
							copiedQwords = CopyStackQwordsSEH(sampledRsp, rawStack.data(), rawStack.size());
						}
						(void)::ResumeThread(hMain);
					}

					lastSampleMs = nowMs;
					if (gotCtx) {
						const std::string ripStr   = FormatAddressWithModule(sampledRip);
						const std::string stackStr = FormatHitchStackPreview(rawStack.data(), copiedQwords);
						++samplesInStall;
						++totalSamplesLogged;
						spdlog::info(
							"[HITCH] stallMs={} equipAgeMs={} rip={} stack=[{}]",
							stallMs,
							equipAgeMs,
							ripStr,
							stackStr);
					}
				}
			}
		}

		if (hMain != nullptr) {
			::CloseHandle(hMain);
		}
	}

	inline void StartHitchSamplerIfEnabled()
	{
		if (!g_config.bHitchSampler) {
			return;
		}
		if (g_samplerStarted.exchange(true, std::memory_order_acq_rel)) {
			return;
		}

		try {
			std::thread(&HitchSamplerThreadMain).detach();
			spdlog::info("HitchSampler: background equip-window sampler started (poll=50ms, threshold=250ms, window=10000ms, interval=100ms, stack=512qwords/24frames, cap=80).");
		} catch (const std::exception& e) {
			spdlog::warn("HitchSampler: failed to start sampler thread ({}).", e.what());
		} catch (...) {
			spdlog::warn("HitchSampler: failed to start sampler thread (unknown exception).");
		}
	}

	// =========================================================================
	// 7. LAYER 3: PASSIVE OnSpellCast PAPYRUS EVENT FILTER
	// =========================================================================
	[[nodiscard]] inline std::uint64_t NowMonotonicMs() noexcept
	{
		const auto now = std::chrono::steady_clock::now().time_since_epoch();
		return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
	}

	[[nodiscard]] inline bool IsDuplicateBurst(
		const std::uintptr_t a_casterPtr,
		const std::uint32_t  a_spellFormID,
		const std::uint32_t  a_windowMs) noexcept
	{
		const std::uint64_t nowMs = NowMonotonicMs();
		std::scoped_lock    lk(g_burstMutex);

		for (auto& entry : g_burstRing) {
			if (entry.casterPtr == a_casterPtr && entry.spellFormID == a_spellFormID) {
				if (nowMs >= entry.timestampMs && (nowMs - entry.timestampMs) <= a_windowMs) {
					return true;
				}
				entry.timestampMs = nowMs;
				return false;
			}
		}

		g_burstRing[g_burstCursor] = BurstEntry{ a_casterPtr, a_spellFormID, nowMs };
		g_burstCursor              = (g_burstCursor + 1) % kBurstRingSize;
		return false;
	}

	inline void RecordSuppression(
		const char*          a_reason,
		const std::uintptr_t a_casterPtr,
		const std::uint32_t  a_spellFormID,
		const std::uint8_t   a_spellType,
		const std::uint8_t   a_castingType,
		const std::uint64_t  a_totalSuppressed)
	{
		bool expected = false;
		if (g_stats.loggedFirstSuppression.compare_exchange_strong(expected, true, std::memory_order_relaxed)) {
			spdlog::info(
				"Layer 3 first bogus OnSpellCast suppressed ({}) | spell=0x{:08X} spellType=0x{:02X} castingType=0x{:02X} caster=0x{:X}",
				a_reason,
				a_spellFormID,
				a_spellType,
				a_castingType,
				a_casterPtr);
		} else if (g_config.bVerboseLogging) {
			spdlog::info(
				"Layer 3 suppressed OnSpellCast ({}) | spell=0x{:08X} spellType=0x{:02X} castingType=0x{:02X} caster=0x{:X}",
				a_reason,
				a_spellFormID,
				a_spellType,
				a_castingType,
				a_casterPtr);
		}

		if (g_config.uSummaryLogIntervalEvents > 0u && (a_totalSuppressed % g_config.uSummaryLogIntervalEvents) == 0u) {
			spdlog::info(
				"Layer 3 summary: suppressed {} bogus OnSpellCast events (passiveType={}, constantEffect={}, burstDupes={}; allowedRealCasts={}) | latest=0x{:08X} (type=0x{:02X}, cast=0x{:02X})",
				a_totalSuppressed,
				g_stats.suppressedPassiveType.load(std::memory_order_relaxed),
				g_stats.suppressedConstantEffect.load(std::memory_order_relaxed),
				g_stats.suppressedBurstDuplicate.load(std::memory_order_relaxed),
				g_stats.allowedRealCasts.load(std::memory_order_relaxed),
				a_spellFormID,
				a_spellType,
				a_castingType);
		}
	}

	inline std::int32_t ReceiveSpellCastEventHook(void* a_sink, const TESSpellCastEventLayout* a_event)
	{
		if (!g_config.bEnabled || a_event == nullptr || a_event->caster == nullptr || a_event->spellFormID == 0 || g_getFormByID == nullptr) {
			return g_origReceiveEvent(a_sink, a_event);
		}

		void* spellForm = g_getFormByID(a_event->spellFormID);
		if (spellForm == nullptr) {
			return 0;  // BSEventNotifyControl::kContinue (matches vanilla ADDRLIB_119271)
		}

		std::uint8_t formType    = 0;
		std::uint8_t spellType   = 0;
		std::uint8_t castingType = 0xFF;
		if (!ReadSpellMetadataSEH(spellForm, formType, spellType, castingType)) {
			return g_origReceiveEvent(a_sink, a_event);
		}

		if (formType == Offsets::kFormTypeENCH) {
			return 0;  // Vanilla ADDRLIB_119271 already skips 0x1B (EnchantmentItem)
		}

		const auto casterPtr = reinterpret_cast<std::uintptr_t>(a_event->caster);

		if (formType == Offsets::kFormTypeSPEL) {
			// Passive SpellTypes (Ability = 0x04, Disease/Weather = 0x01, Addiction = 0x0A)
			if (g_config.bFilterPassiveSpellTypes &&
				(spellType == Offsets::kSpellTypeAbility ||
				 spellType == Offsets::kSpellTypeDisease ||
				 spellType == Offsets::kSpellTypeAddiction)) {
				const auto c1    = g_stats.suppressedPassiveType.fetch_add(1, std::memory_order_relaxed) + 1;
				const auto total = c1 +
				                   g_stats.suppressedConstantEffect.load(std::memory_order_relaxed) +
				                   g_stats.suppressedBurstDuplicate.load(std::memory_order_relaxed);
				RecordSuppression("passiveSpellType", casterPtr, a_event->spellFormID, spellType, castingType, total);
				return 0;
			}

			// Constant Effect (castingType == 0x00) SpellItems
			if (g_config.bFilterConstantEffectSpells && castingType == Offsets::kCastingTypeConstantEffect) {
				const auto c2    = g_stats.suppressedConstantEffect.fetch_add(1, std::memory_order_relaxed) + 1;
				const auto total = g_stats.suppressedPassiveType.load(std::memory_order_relaxed) +
				                   c2 +
				                   g_stats.suppressedBurstDuplicate.load(std::memory_order_relaxed);
				RecordSuppression("constantEffect", casterPtr, a_event->spellFormID, spellType, castingType, total);
				return 0;
			}
		}

		// Short-window duplicate burst coalescer for active casts on the same (caster, spellFormID)
		if (g_config.bCoalesceDuplicateBursts && IsDuplicateBurst(casterPtr, a_event->spellFormID, g_config.uBurstWindowMs)) {
			const auto c3    = g_stats.suppressedBurstDuplicate.fetch_add(1, std::memory_order_relaxed) + 1;
			const auto total = g_stats.suppressedPassiveType.load(std::memory_order_relaxed) +
			                   g_stats.suppressedConstantEffect.load(std::memory_order_relaxed) +
			                   c3;
			RecordSuppression("burstDuplicate", casterPtr, a_event->spellFormID, spellType, castingType, total);
			return 0;
		}

		const auto allowed = g_stats.allowedRealCasts.fetch_add(1, std::memory_order_relaxed) + 1;
		if (g_config.bVerboseLogging) {
			spdlog::info(
				"Layer 3 allowed active OnSpellCast #{} | spell=0x{:08X} formType=0x{:02X} spellType=0x{:02X} castingType=0x{:02X} caster=0x{:X}",
				allowed,
				a_event->spellFormID,
				formType,
				spellType,
				castingType,
				casterPtr);
		}

		return g_origReceiveEvent(a_sink, a_event);
	}

	// =========================================================================
	// 7B. LAYER 4: UI ACTIVEEFFECT SCOPED CONDITION MEMOIZATION & BURST CACHE
	// =========================================================================
	class UiCondMemoScopeGuard
	{
	public:
		UiCondMemoScopeGuard() noexcept
		{
			if (++t_layer4.scopeDepth == 1) {
				t_layer4.mgefTable.Clear();
				t_layer4.wornTable.Clear();
			}
		}

		~UiCondMemoScopeGuard() noexcept
		{
			if (--t_layer4.scopeDepth <= 0) {
				t_layer4.scopeDepth = 0;
				t_layer4.mgefTable.Clear();
				t_layer4.wornTable.Clear();
			}
		}

		UiCondMemoScopeGuard(const UiCondMemoScopeGuard&)            = delete;
		UiCondMemoScopeGuard& operator=(const UiCondMemoScopeGuard&) = delete;
	};

	inline void RecordLayer4CallStats(
		const bool          a_burstHit,
		const double        a_elapsedMs,
		const std::uint64_t a_mgefHitsDelta,
		const std::uint64_t a_mgefMissesDelta,
		const std::uint64_t a_wornHitsDelta,
		const std::uint64_t a_wornMissesDelta)
	{
		Layer4ProfTotals snap{};
		bool             emitFirstProof = false;
		{
			std::scoped_lock lk(g_layer4ProfMutex);
			++g_layer4Prof.calls;
			if (a_burstHit) {
				++g_layer4Prof.burstCacheHits;
			} else {
				++g_layer4Prof.execCalls;
				g_layer4Prof.totalMs += a_elapsedMs;
				if (a_elapsedMs > g_layer4Prof.maxMs) {
					g_layer4Prof.maxMs = a_elapsedMs;
				}
			}
			g_layer4Prof.mgefHits += a_mgefHitsDelta;
			g_layer4Prof.mgefMisses += a_mgefMissesDelta;
			g_layer4Prof.wornHits += a_wornHitsDelta;
			g_layer4Prof.wornMisses += a_wornMissesDelta;

			if (!g_layer4Prof.loggedFirstProof &&
				(a_burstHit || a_mgefHitsDelta > 0u || a_wornHitsDelta > 0u)) {
				g_layer4Prof.loggedFirstProof = true;
				emitFirstProof                = true;
			}
			snap = g_layer4Prof;
		}

		if (emitFirstProof) {
			if (g_config.bProfileEquipMs) {
				spdlog::info(
					"Layer 4 first UI ActiveEffect memo/cache hit | calls={} burstHits={} mgef={}/{} worn={}/{} lastMs={:.2f}",
					snap.calls,
					snap.burstCacheHits,
					snap.mgefHits,
					snap.mgefHits + snap.mgefMisses,
					snap.wornHits,
					snap.wornHits + snap.wornMisses,
					a_elapsedMs);
			} else {
				spdlog::info(
					"Layer 4 first UI ActiveEffect memo/cache hit | calls={} burstHits={} mgef={}/{} worn={}/{}",
					snap.calls,
					snap.burstCacheHits,
					snap.mgefHits,
					snap.mgefHits + snap.mgefMisses,
					snap.wornHits,
					snap.wornHits + snap.wornMisses);
			}
		}

		const bool isSlow     = (!a_burstHit && a_elapsedMs > 25.0);
		const bool isPeriodic = (!a_burstHit && snap.execCalls > 0u && (snap.execCalls % 25u) == 0u);
		if (g_config.bProfileEquipMs && (isPeriodic || isSlow)) {
			const double avgExecMs = (snap.execCalls > 0u)
				? (snap.totalMs / static_cast<double>(snap.execCalls))
				: 0.0;
			const double mgefTotal = static_cast<double>(snap.mgefHits + snap.mgefMisses);
			const double mgefPct   = (mgefTotal > 0.0) ? (100.0 * static_cast<double>(snap.mgefHits) / mgefTotal) : 0.0;
			const double wornTotal = static_cast<double>(snap.wornHits + snap.wornMisses);
			const double wornPct   = (wornTotal > 0.0) ? (100.0 * static_cast<double>(snap.wornHits) / wornTotal) : 0.0;
			spdlog::info(
				"[PROF] Layer4 1016586{} | calls={} exec={} burstHits={} lastMs={:.2f} totalMs={:.2f} maxMs={:.2f} avgExecMs={:.2f} mgefHits={}/{} ({:.1f}%) wornHits={}/{} ({:.1f}%)",
				isSlow ? " [SLOW]" : "",
				snap.calls,
				snap.execCalls,
				snap.burstCacheHits,
				a_elapsedMs,
				snap.totalMs,
				snap.maxMs,
				avgExecMs,
				snap.mgefHits,
				snap.mgefHits + snap.mgefMisses,
				mgefPct,
				snap.wornHits,
				snap.wornHits + snap.wornMisses,
				wornPct);
		} else if (!g_config.bProfileEquipMs &&
			g_config.uSummaryLogIntervalEvents > 0u &&
			!a_burstHit &&
			snap.execCalls > 0u &&
			(snap.execCalls % g_config.uSummaryLogIntervalEvents) == 0u) {
			spdlog::info(
				"Layer 4 summary: calls={} exec={} burstHits={} mgefHits={}/{} wornHits={}/{}",
				snap.calls,
				snap.execCalls,
				snap.burstCacheHits,
				snap.mgefHits,
				snap.mgefHits + snap.mgefMisses,
				snap.wornHits,
				snap.wornHits + snap.wornMisses);
		}
	}

	inline float UiActiveEffect1016586Hook(void* a_actor, const std::uint8_t a_p2, const std::uint8_t a_p3)
	{
		if (!g_config.bEnabled || !g_config.bEnableUiActiveEffectMemo) {
			return g_orig1016586(a_actor, a_p2, a_p3);
		}

		const auto          actorAddr        = reinterpret_cast<std::uintptr_t>(a_actor);
		const std::uint64_t epochNow         = g_equipEpoch.load(std::memory_order_acquire);
		const std::uint32_t cacheMs          = g_config.uUiActiveEffectCacheMs;
		const bool          needProfileTimer = g_config.bProfileEquipMs;
		const bool          useBurstCache    = (cacheMs > 0u && t_layer4.scopeDepth == 0);
		const std::int64_t  qpcStart         = (useBurstCache || needProfileTimer) ? QpcNow() : 0;

		if (useBurstCache) {
			const double maxAgeMs = static_cast<double>(cacheMs);
			for (const auto& entry : t_layer4.burstCache) {
				if (entry.valid &&
					entry.actor == actorAddr &&
					entry.p2 == a_p2 &&
					entry.p3 == a_p3 &&
					entry.epoch == epochNow &&
					QpcElapsedMs(entry.qpcTimestamp, qpcStart) < maxAgeMs) {
					RecordLayer4CallStats(true, 0.0, 0u, 0u, 0u, 0u);
					return entry.result;
				}
			}
		}

		const std::uint64_t mgefHitsBefore   = t_layer4.mgefHitsLocal;
		const std::uint64_t mgefMissesBefore = t_layer4.mgefMissesLocal;
		const std::uint64_t wornHitsBefore   = t_layer4.wornHitsLocal;
		const std::uint64_t wornMissesBefore = t_layer4.wornMissesLocal;

		float result = 0.0f;
		{
			UiCondMemoScopeGuard scopeGuard;
			result = g_orig1016586(a_actor, a_p2, a_p3);
		}

		const bool         storeBurstCache = (useBurstCache && g_equipEpoch.load(std::memory_order_acquire) == epochNow);
		const std::int64_t qpcEnd          = (storeBurstCache || needProfileTimer) ? QpcNow() : 0;
		const double       elapsedMs       = needProfileTimer ? QpcElapsedMs(qpcStart, qpcEnd) : 0.0;

		if (storeBurstCache) {
			bool updated = false;
			for (auto& entry : t_layer4.burstCache) {
				if (entry.valid && entry.actor == actorAddr && entry.p2 == a_p2 && entry.p3 == a_p3) {
					entry.epoch        = epochNow;
					entry.qpcTimestamp = qpcEnd;
					entry.result       = result;
					updated            = true;
					break;
				}
			}
			if (!updated) {
				t_layer4.burstCache[t_layer4.burstCursor] = UiBurstCacheEntry{
					actorAddr,
					epochNow,
					qpcEnd,
					result,
					a_p2,
					a_p3,
					true
				};
				t_layer4.burstCursor = (t_layer4.burstCursor + 1u) % kUiBurstCacheSize;
			}
		}

		RecordLayer4CallStats(
			false,
			elapsedMs,
			t_layer4.mgefHitsLocal - mgefHitsBefore,
			t_layer4.mgefMissesLocal - mgefMissesBefore,
			t_layer4.wornHitsLocal - wornHitsBefore,
			t_layer4.wornMissesLocal - wornMissesBefore);

		return result;
	}

	inline std::uint8_t HasMgefKwHook(void* a_magicTarget, void* a_keyword)
	{
		if (t_layer4.scopeDepth <= 0) [[likely]] {
			return g_origHasMgefKw(a_magicTarget, a_keyword);
		}

		const auto   targetAddr = reinterpret_cast<std::uintptr_t>(a_magicTarget);
		const auto   kwAddr     = reinterpret_cast<std::uintptr_t>(a_keyword);
		std::uint8_t cached     = 0u;
		if (t_layer4.mgefTable.Lookup(targetAddr, kwAddr, cached)) {
			++t_layer4.mgefHitsLocal;
			return cached;
		}

		const std::uint8_t res = g_origHasMgefKw(a_magicTarget, a_keyword);
		t_layer4.mgefTable.Insert(targetAddr, kwAddr, res);
		++t_layer4.mgefMissesLocal;
		return res;
	}

	inline std::int32_t WornHasKwHook(
		void*              a_actor,
		void*              a_keyword,
		const std::uint8_t a_flag1,
		const std::uint8_t a_flag2,
		const std::uint64_t a_filterPtr)
	{
		if (t_layer4.scopeDepth <= 0) [[likely]] {
			return g_origWornHasKw(a_actor, a_keyword, a_flag1, a_flag2, a_filterPtr);
		}

		const auto   actorAddr = reinterpret_cast<std::uintptr_t>(a_actor);
		const auto   kwAddr    = reinterpret_cast<std::uintptr_t>(a_keyword);
		std::int32_t cached    = 0;
		if (t_layer4.wornTable.Lookup(actorAddr, kwAddr, a_flag1, a_flag2, a_filterPtr, cached)) {
			++t_layer4.wornHitsLocal;
			return cached;
		}

		const std::int32_t res = g_origWornHasKw(a_actor, a_keyword, a_flag1, a_flag2, a_filterPtr);
		t_layer4.wornTable.Insert(actorAddr, kwAddr, a_flag1, a_flag2, a_filterPtr, res);
		++t_layer4.wornMissesLocal;
		return res;
	}

	// =========================================================================
	// 8. HOOK INSTALLATION (WITH MANDATORY LAYER 2 RUNTIME SAFETY GATE)
	// =========================================================================
	inline bool InstallLayer1Hook()
	{
		if (g_shipPerkVtblAddr == 0 || g_expectedShipPerkReceiveAddr == 0) {
			spdlog::warn("Layer 1: cannot install hook (missing resolved Address Library IDs 465787/119815).");
			return false;
		}

		REL::Relocation<std::uintptr_t> vtbl{ g_shipPerkVtblAddr };
		const auto                      prevAddr = vtbl.write_vfunc(1, &ReceivePerkChangedHook);
		g_origReceivePerkChanged                 = reinterpret_cast<ReceivePerkChangedFn>(prevAddr);

		spdlog::info(
			"Layer 1 hook 'SpaceshipEventHandler::ReceiveEvent(PerkChanged::Event)' installed on vtbl+0x08 -> chained target 0x{:X} (matchesVanilla={})",
			prevAddr,
			prevAddr == g_expectedShipPerkReceiveAddr);

		return g_origReceivePerkChanged != nullptr;
	}

	inline bool InstallLayer2Hooks()
	{
		if (g_drainCaller1Addr == 0 || g_drainCaller2Addr == 0 || g_drainCaller3Addr == 0 ||
			g_expectedTaskQueueDrainAddr == 0 || g_applyPerkAddr == 0 || g_removePerkAddr == 0 ||
			g_expectedOnPerkChangedAddr == 0 || g_getFormByID == nullptr) {
			spdlog::warn("Layer 2: skipping install (one or more required Address Library IDs failed to resolve); Layers 1 & 3 remain active.");
			return false;
		}

		auto& trampoline = SFSE::GetTrampoline();
		if (trampoline.empty() || trampoline.free_size() < 80u) {
			spdlog::warn("Layer 2: skipping install (trampoline unavailable or insufficient capacity={}); Layers 1 & 3 remain active.", trampoline.free_size());
			return false;
		}

		struct CallsiteCheck
		{
			const char*    label;
			std::uintptr_t siteAddr;
			std::uint8_t   expectedOpcode;
			std::uintptr_t expectedTarget;
		};

		const std::array<CallsiteCheck, 5> sites{ {
			{ "ADDRLIB_99398+0x858 -> ADDRLIB_99961 (TaskQueueDrain main)", g_drainCaller1Addr + Offsets::kTaskQueueDrainCaller1Offset, Offsets::kOpcodeCallRel32, g_expectedTaskQueueDrainAddr },
			{ "ADDRLIB_99410+0x34  -> ADDRLIB_99961 (TaskQueueDrain secondary)", g_drainCaller2Addr + Offsets::kTaskQueueDrainCaller2Offset, Offsets::kOpcodeCallRel32, g_expectedTaskQueueDrainAddr },
			{ "ADDRLIB_97759+0x3E  -> ADDRLIB_99961 (TaskQueueDrain tail-call)", g_drainCaller3Addr + Offsets::kTaskQueueDrainCaller3Offset, Offsets::kOpcodeJmpRel32, g_expectedTaskQueueDrainAddr },
			{ "ADDRLIB_67616+0xC4  -> ADDRLIB_101223 (ApplyPerk -> OnPerkChanged)", g_applyPerkAddr + Offsets::kApplyPerkOnChangedOffset, Offsets::kOpcodeCallRel32, g_expectedOnPerkChangedAddr },
			{ "ADDRLIB_67617+0x8D  -> ADDRLIB_101223 (RemovePerk -> OnPerkChanged)", g_removePerkAddr + Offsets::kRemovePerkOnChangedOffset, Offsets::kOpcodeCallRel32, g_expectedOnPerkChangedAddr },
		} };

		// All-or-nothing runtime opcode + rel32 target verification BEFORE patching ANY site.
		bool allSitesValid = true;
		for (const auto& site : sites) {
			std::uint8_t   actualOpcode = 0u;
			std::uintptr_t actualTarget = 0u;
			if (!ValidateRel32BranchSiteSEH(site.siteAddr, site.expectedOpcode, site.expectedTarget, actualOpcode, actualTarget)) {
				spdlog::warn(
					"Layer 2 safety gate FAILED for '{}' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
					site.label,
					site.siteAddr,
					site.expectedOpcode,
					site.expectedTarget,
					actualOpcode,
					actualTarget);
				allSitesValid = false;
			}
		}

		if (!allSitesValid) {
			spdlog::warn("Layer 2: skipping install (no callsites patched); Layers 1 & 3 remain active.");
			return false;
		}

		// All 5 sites verified -> set originals and install all 5 hooks atomically.
		g_origTaskQueueDrain = reinterpret_cast<TaskQueueDrainFn>(g_expectedTaskQueueDrainAddr);
		g_origOnPerkChanged  = reinterpret_cast<OnPerkChangedFn>(g_expectedOnPerkChangedAddr);

		const auto prev1 = trampoline.write_call<5>(sites[0].siteAddr, &TaskQueueDrainMainHook);
		const auto prev2 = trampoline.write_call<5>(sites[1].siteAddr, &TaskQueueDrainHook);
		const auto prev3 = trampoline.write_branch<5>(sites[2].siteAddr, &TaskQueueDrainHook);
		const auto prev4 = trampoline.write_call<5>(sites[3].siteAddr, &OnPerkChangedHook);
		const auto prev5 = trampoline.write_call<5>(sites[4].siteAddr, &OnPerkChangedHook);

		spdlog::info(
			"Layer 2 hooks installed (5/5 safety-gated callsites patched, trampoline used={}/{} bytes) | site1=0x{:X} site2=0x{:X} site3=0x{:X} site4=0x{:X} site5=0x{:X}",
			trampoline.allocated_size(),
			trampoline.capacity(),
			prev1,
			prev2,
			prev3,
			prev4,
			prev5);

		return true;
	}

	inline bool InstallLayer3Hook()
	{
		if (g_vtblAddr == 0 || g_expectedReceiveAddr == 0 || g_getFormByID == nullptr) {
			spdlog::error("Layer 3: cannot install hook (missing resolved Address Library IDs 465422/119271/47401).");
			return false;
		}

		REL::Relocation<std::uintptr_t> vtbl{ g_vtblAddr };
		const auto                      prevAddr = vtbl.write_vfunc(1, &ReceiveSpellCastEventHook);
		g_origReceiveEvent                       = reinterpret_cast<ReceiveEventFn>(prevAddr);

		spdlog::info(
			"Layer 3 hook 'GameScript::BasicEventHandler::ReceiveEvent(TESSpellCastEvent)' installed on vtbl+0x08 -> chained target 0x{:X} (matchesVanilla={})",
			prevAddr,
			prevAddr == g_expectedReceiveAddr);

		return g_origReceiveEvent != nullptr;
	}

	inline bool InstallLayer4Hooks()
	{
		if (!g_config.bEnableUiActiveEffectMemo) {
			spdlog::info("Layer 4: bEnableUiActiveEffectMemo=false; skipping UI ActiveEffect memoization hooks.");
			return true;
		}

		if (g_expected1016586Addr == 0) {
			spdlog::warn("Layer 4: skipping install (Address Library ID 1016586 failed to resolve); Layers 1-3 remain active.");
			return false;
		}

		auto& trampoline = SFSE::GetTrampoline();
		if (trampoline.empty() || trampoline.free_size() < 256u) {
			spdlog::warn("Layer 4: skipping install (trampoline unavailable or insufficient capacity={}); Layers 1-3 remain active.", trampoline.free_size());
			return false;
		}

		g_orig1016586 = reinterpret_cast<UiActiveEffect1016586Fn>(g_expected1016586Addr);

		std::size_t hooked1016586 = 0u;
		for (std::size_t i = 0u; i < Offsets::kUiActiveEffect1016586Callers.size(); ++i) {
			const auto&          def        = Offsets::kUiActiveEffect1016586Callers[i];
			const std::uintptr_t callerAddr = g_layer4CallerAddrs[i];
			if (callerAddr == 0u) {
				spdlog::warn("Layer 4: skipping '{}' (caller ID {} failed to resolve).", def.label, def.callerID);
				continue;
			}

			const std::uintptr_t siteAddr     = callerAddr + def.callOffset;
			std::uint8_t         actualOpcode = 0u;
			std::uintptr_t       actualTarget = 0u;
			if (!ValidateRel32BranchSiteSEH(siteAddr, Offsets::kOpcodeCallRel32, g_expected1016586Addr, actualOpcode, actualTarget)) {
				spdlog::warn(
					"Layer 4 safety gate FAILED for '{}' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
					def.label,
					siteAddr,
					Offsets::kOpcodeCallRel32,
					g_expected1016586Addr,
					actualOpcode,
					actualTarget);
				continue;
			}

			(void)trampoline.write_call<5>(siteAddr, &UiActiveEffect1016586Hook);
			++hooked1016586;
		}

		if (hooked1016586 == 0u) {
			spdlog::warn("Layer 4: 0/12 ADDRLIB_1016586 callsites verified; skipping condition memo hooks.");
			return false;
		}

		std::size_t hookedMgefKw = 0u;
		if (g_hasMgefKwCallerAddr != 0u && g_expectedHasMgefKwAddr != 0u) {
			const std::uintptr_t siteAddr     = g_hasMgefKwCallerAddr + Offsets::kHasMgefKwCallOffset;
			std::uint8_t         actualOpcode = 0u;
			std::uintptr_t       actualTarget = 0u;
			if (ValidateRel32BranchSiteSEH(siteAddr, Offsets::kOpcodeCallRel32, g_expectedHasMgefKwAddr, actualOpcode, actualTarget)) {
				g_origHasMgefKw = reinterpret_cast<HasMgefKwFn>(g_expectedHasMgefKwAddr);
				(void)trampoline.write_call<5>(siteAddr, &HasMgefKwHook);
				hookedMgefKw = 1u;
			} else {
				spdlog::warn(
					"Layer 4 safety gate FAILED for 'ADDRLIB_65299+0x38 -> ADDRLIB_96671 (HasMagicEffectKeyword)' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
					siteAddr,
					Offsets::kOpcodeCallRel32,
					g_expectedHasMgefKwAddr,
					actualOpcode,
					actualTarget);
			}
		} else {
			spdlog::warn("Layer 4: skipping HasMagicEffectKeyword hook (missing IDs 65299/96671).");
		}

		std::size_t hookedWornKw = 0u;
		if (g_wornHasKwCallerAddr != 0u && g_expectedWornHasKwAddr != 0u) {
			g_origWornHasKw = reinterpret_cast<WornHasKwFn>(g_expectedWornHasKwAddr);
			const std::array<std::pair<const char*, std::size_t>, 2> wornSites{ {
				{ "ADDRLIB_65300+0x77 -> ADDRLIB_63619 (WornHasKeyword formList)", Offsets::kWornHasKwCall1Offset },
				{ "ADDRLIB_65300+0x9C -> ADDRLIB_63619 (WornHasKeyword single)", Offsets::kWornHasKwCall2Offset },
			} };
			for (const auto& [label, off] : wornSites) {
				const std::uintptr_t siteAddr     = g_wornHasKwCallerAddr + off;
				std::uint8_t         actualOpcode = 0u;
				std::uintptr_t       actualTarget = 0u;
				if (ValidateRel32BranchSiteSEH(siteAddr, Offsets::kOpcodeCallRel32, g_expectedWornHasKwAddr, actualOpcode, actualTarget)) {
					(void)trampoline.write_call<5>(siteAddr, &WornHasKwHook);
					++hookedWornKw;
				} else {
					spdlog::warn(
						"Layer 4 safety gate FAILED for '{}' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
						label,
						siteAddr,
						Offsets::kOpcodeCallRel32,
						g_expectedWornHasKwAddr,
						actualOpcode,
						actualTarget);
				}
			}
		} else {
			spdlog::warn("Layer 4: skipping WornHasKeyword hooks (missing IDs 65300/63619).");
		}

		const std::size_t totalHooked = hooked1016586 + hookedMgefKw + hookedWornKw;
		spdlog::info(
			"Layer 4 hooks installed | 1016586={}/12 HasMagicEffectKeyword(96671)={}/1 WornHasKeyword(63619)={}/2 total={}/15 (trampoline used={}/{} bytes)",
			hooked1016586,
			hookedMgefKw,
			hookedWornKw,
			totalHooked,
			trampoline.allocated_size(),
			trampoline.capacity());

		return (hooked1016586 == 12u) && (hookedMgefKw == 1u) && (hookedWornKw == 2u);
	}

	inline bool InstallProfilerHooks()
	{
		const bool needOuterEquipEpoch = g_config.bEnabled && g_config.bEnableUiActiveEffectMemo && (g_config.uUiActiveEffectCacheMs > 0u);
		if (!g_config.bProfileEquipMs && !g_config.bHitchSampler && !needOuterEquipEpoch) {
			spdlog::info("Diagnostics: bProfileEquipMs=false, bHitchSampler=false, and Layer 4 burst cache disabled; skipping outer equip hooks.");
			return true;
		}

		if (!g_config.bProfileEquipMs && (g_config.bHitchSampler || needOuterEquipEpoch)) {
			const char* tag = g_config.bHitchSampler ? "EquipEpoch/HitchSampler" : "Layer 4 EquipEpoch";
			if (g_doEquipCallerAddr == 0 || g_expectedDoEquipAddr == 0 ||
				g_doUnequipCallerAddr == 0 || g_expectedDoUnequipAddr == 0) {
				spdlog::warn("{}: skipping outer equip hooks (missing resolved Address Library IDs 101544/100698/101545/100704).", tag);
				return false;
			}

			auto& trampoline = SFSE::GetTrampoline();
			if (trampoline.empty() || trampoline.free_size() < 32u) {
				spdlog::warn("{}: skipping outer equip hooks (trampoline unavailable or insufficient capacity={}).", tag, trampoline.free_size());
				return false;
			}

			struct SamplerSiteCheck
			{
				const char*    label;
				std::uintptr_t siteAddr;
				std::uint8_t   expectedOpcode;
				std::uintptr_t expectedTarget;
			};

			const std::array<SamplerSiteCheck, 2> sites{ {
				{ "ADDRLIB_101544+0xD2  -> ADDRLIB_100698 (DoEquip)", g_doEquipCallerAddr + Offsets::kDoEquipCallOffset, Offsets::kOpcodeCallRel32, g_expectedDoEquipAddr },
				{ "ADDRLIB_101545+0xCF  -> ADDRLIB_100704 (DoUnequip)", g_doUnequipCallerAddr + Offsets::kDoUnequipCallOffset, Offsets::kOpcodeCallRel32, g_expectedDoUnequipAddr },
			} };

			bool allSitesValid = true;
			for (const auto& site : sites) {
				std::uint8_t   actualOpcode = 0u;
				std::uintptr_t actualTarget = 0u;
				if (!ValidateRel32BranchSiteSEH(site.siteAddr, site.expectedOpcode, site.expectedTarget, actualOpcode, actualTarget)) {
					spdlog::warn(
						"{} safety gate FAILED for '{}' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
						tag,
						site.label,
						site.siteAddr,
						site.expectedOpcode,
						site.expectedTarget,
						actualOpcode,
						actualTarget);
					allSitesValid = false;
				}
			}

			if (!allSitesValid) {
				spdlog::warn("{}: skipping outer equip hooks (no callsites patched); Layers 1-4 remain active.", tag);
				return false;
			}

			g_origDoEquip   = reinterpret_cast<DoEquipFn>(g_expectedDoEquipAddr);
			g_origDoUnequip = reinterpret_cast<DoEquipFn>(g_expectedDoUnequipAddr);

			const auto prev1 = trampoline.write_call<5>(sites[0].siteAddr, &DoEquipHook);
			const auto prev2 = trampoline.write_call<5>(sites[1].siteAddr, &DoUnequipHook);

			spdlog::info(
				"{}: outer equip hooks installed (2/2 safety-gated callsites patched, trampoline used={}/{} bytes) | site1=0x{:X} site2=0x{:X}",
				tag,
				trampoline.allocated_size(),
				trampoline.capacity(),
				prev1,
				prev2);

			return true;
		}

		if (g_doEquipCallerAddr == 0 || g_expectedDoEquipAddr == 0 ||
			g_doUnequipCallerAddr == 0 || g_expectedDoUnequipAddr == 0 ||
			g_reapplyCaller1Addr == 0 || g_reapplyCaller2Addr == 0 || g_expectedReapplyArmorAddr == 0) {
			spdlog::warn("Profiler: skipping outer equip hooks (missing resolved Address Library IDs 101544/100698/101545/100704/101864/101933/101865).");
			return false;
		}

		auto& trampoline = SFSE::GetTrampoline();
		if (trampoline.empty() || trampoline.free_size() < 96u) {
			spdlog::warn("Profiler: skipping outer equip hooks (trampoline unavailable or insufficient capacity={}).", trampoline.free_size());
			return false;
		}

		struct ProfilerSiteCheck
		{
			const char*    label;
			std::uintptr_t siteAddr;
			std::uint8_t   expectedOpcode;
			std::uintptr_t expectedTarget;
		};

		const std::array<ProfilerSiteCheck, 6> sites{ {
			{ "ADDRLIB_101544+0xD2  -> ADDRLIB_100698 (DoEquip)", g_doEquipCallerAddr + Offsets::kDoEquipCallOffset, Offsets::kOpcodeCallRel32, g_expectedDoEquipAddr },
			{ "ADDRLIB_101545+0xCF  -> ADDRLIB_100704 (DoUnequip)", g_doUnequipCallerAddr + Offsets::kDoUnequipCallOffset, Offsets::kOpcodeCallRel32, g_expectedDoUnequipAddr },
			{ "ADDRLIB_100698+0x58A -> ADDRLIB_101864 (EquipReapply)", g_expectedDoEquipAddr + Offsets::kDoEquipReapply101864Off, Offsets::kOpcodeCallRel32, g_reapplyCaller1Addr },
			{ "ADDRLIB_100704+0x892 -> ADDRLIB_101864 (UnequipReapply)", g_expectedDoUnequipAddr + Offsets::kDoUnequipReapply101864Off, Offsets::kOpcodeCallRel32, g_reapplyCaller1Addr },
			{ "ADDRLIB_101864+0x165 -> ADDRLIB_101865 (ReapplyArmor CALL)", g_reapplyCaller1Addr + Offsets::kReapplyArmorCaller1Offset, Offsets::kOpcodeCallRel32, g_expectedReapplyArmorAddr },
			{ "ADDRLIB_101933+0x04  -> ADDRLIB_101865 (ReapplyArmor JMP)", g_reapplyCaller2Addr + Offsets::kReapplyArmorCaller2Offset, Offsets::kOpcodeJmpRel32, g_expectedReapplyArmorAddr },
		} };

		bool allSitesValid = true;
		for (const auto& site : sites) {
			std::uint8_t   actualOpcode = 0u;
			std::uintptr_t actualTarget = 0u;
			if (!ValidateRel32BranchSiteSEH(site.siteAddr, site.expectedOpcode, site.expectedTarget, actualOpcode, actualTarget)) {
				spdlog::warn(
					"Profiler safety gate FAILED for '{}' at 0x{:X}: expected opcode=0x{:02X} target=0x{:X}, got opcode=0x{:02X} target=0x{:X}.",
					site.label,
					site.siteAddr,
					site.expectedOpcode,
					site.expectedTarget,
					actualOpcode,
					actualTarget);
				allSitesValid = false;
			}
		}

		if (!allSitesValid) {
			spdlog::warn("Profiler: skipping outer equip hooks (no profiler callsites patched); Layers 1-3 remain active.");
			return false;
		}

		g_origDoEquip       = reinterpret_cast<DoEquipFn>(g_expectedDoEquipAddr);
		g_origDoUnequip     = reinterpret_cast<DoEquipFn>(g_expectedDoUnequipAddr);
		g_origReapply101864 = reinterpret_cast<Reapply101864Fn>(g_reapplyCaller1Addr);
		g_origReapplyArmor  = reinterpret_cast<ReapplyArmorFn>(g_expectedReapplyArmorAddr);

		const auto prev1 = trampoline.write_call<5>(sites[0].siteAddr, &DoEquipHook);
		const auto prev2 = trampoline.write_call<5>(sites[1].siteAddr, &DoUnequipHook);
		const auto prev3 = trampoline.write_call<5>(sites[2].siteAddr, &Reapply101864Hook);
		const auto prev4 = trampoline.write_call<5>(sites[3].siteAddr, &Reapply101864Hook);
		const auto prev5 = trampoline.write_call<5>(sites[4].siteAddr, &ReapplyArmorProfileHook);
		const auto prev6 = trampoline.write_branch<5>(sites[5].siteAddr, &ReapplyArmorProfileHook);

		spdlog::info(
			"Profiler hooks installed (6/6 safety-gated callsites patched, trampoline used={}/{} bytes) | site1=0x{:X} site2=0x{:X} site3=0x{:X} site4=0x{:X} site5=0x{:X} site6=0x{:X}",
			trampoline.allocated_size(),
			trampoline.capacity(),
			prev1,
			prev2,
			prev3,
			prev4,
			prev5,
			prev6);

		return true;
	}

	inline bool InstallHooks()
	{
		if (g_hooksInstalled.exchange(true)) {
			return true;
		}

		const bool layer1Ok   = InstallLayer1Hook();
		const bool layer2Ok   = InstallLayer2Hooks();
		const bool layer3Ok   = InstallLayer3Hook();
		const bool layer4Ok   = InstallLayer4Hooks();
		const bool profilerOk = InstallProfilerHooks();

		spdlog::info(
			"EquipGuard: hook summary | layer1={} layer2={} layer3={} layer4={} outerEquip={}",
			layer1Ok,
			layer2Ok,
			layer3Ok,
			layer4Ok,
			profilerOk);
		return layer1Ok && layer2Ok && layer3Ok && layer4Ok && profilerOk;
	}

	inline void OnSFSEMessage(SFSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg != nullptr && a_msg->type == SFSE::MessagingInterface::kPostLoad) {
			const bool ok = InstallHooks();
			spdlog::info("EquipGuard: hook installation complete (allOk={}).", ok);
			StartHitchSamplerIfEnabled();
		}
	}
}

// =============================================================================
// 9. SFSE 0.2.21+ PLUGIN EXPORTS (Address Library V2 / Format 5 compatible)
// =============================================================================
SFSEPluginVersion = []() noexcept {
	SFSE::PluginVersionData data{};
	data.PluginVersion(REL::Version{ 1, 0, 0, 0 });
	data.PluginName("EquipGuard");
	data.AuthorName("FearTheReaper");
	// 0x4 (1 << 2) = kAddressIndependence_AddressLibraryV2 (Format 5)
	data.addressIndependence = 0x4u;
	// 0x1 (1 << 0) = kStructureIndependence_NoStructs | 0x8 (1 << 3) = kStructureIndependence_1_14_70_Layout
	data.structureCompatibility = 0x1u | 0x8u;
	data.CompatibleVersions({ REL::Version{ 1, 16, 244, 0 } });
	return data;
}();

SFSEPluginLoad(const SFSE::LoadInterface* a_sfse)
{
	EquipGuard::InitLogger();
	if (a_sfse == nullptr) {
		spdlog::error("EquipGuard: SFSE::LoadInterface is null.");
		return false;
	}

	const auto runtimeVer = a_sfse->RuntimeVersion();
	spdlog::info(
		"EquipGuard v1.0.0.0 loading... (SFSE=0x{:08X}, Starfield={}.{}.{}.{})",
		a_sfse->SFSEVersion(),
		runtimeVer.major(),
		runtimeVer.minor(),
		runtimeVer.patch(),
		runtimeVer.build());

	EquipGuard::LoadConfig();

	if (!EquipGuard::g_addrLib.Load(runtimeVer)) {
		spdlog::error("EquipGuard: Format-5 Address Library load failed; plugin inactive.");
		return true;
	}

	const auto base = EquipGuard::g_addrLib.Base();
	EquipGuard::InitProfilerSupport(base);
	auto rva = [base](const std::uintptr_t a_addr) noexcept -> std::uintptr_t {
		return a_addr != 0 ? (a_addr - base) : 0;
	};

	// Resolve Layer 1 IDs
	EquipGuard::g_shipPerkVtblAddr            = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kSpaceshipPerkVtblID);
	EquipGuard::g_expectedShipPerkReceiveAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kSpaceshipPerkReceiveEventID);

	// Resolve Layer 2 IDs
	EquipGuard::g_drainCaller1Addr           = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kTaskQueueDrainCaller1ID);
	EquipGuard::g_drainCaller2Addr           = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kTaskQueueDrainCaller2ID);
	EquipGuard::g_drainCaller3Addr           = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kTaskQueueDrainCaller3ID);
	EquipGuard::g_expectedTaskQueueDrainAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kTaskQueueDrainTargetID);
	EquipGuard::g_applyPerkAddr              = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kBGSPerkApplyPerkID);
	EquipGuard::g_removePerkAddr             = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kBGSPerkRemovePerkID);
	EquipGuard::g_expectedOnPerkChangedAddr  = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kActorOnPerkChangedID);

	// Resolve Layer 3 IDs
	EquipGuard::g_vtblAddr            = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kBasicEventHandlerSpellCastVtblID);
	EquipGuard::g_expectedReceiveAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kBasicEventHandlerReceiveEventID);
	const auto getFormAddr            = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kTESFormGetFormByID);
	EquipGuard::g_getFormByID         = reinterpret_cast<EquipGuard::GetFormByIDFn>(getFormAddr);

	// Resolve Outer Equip / Diagnostics IDs
	EquipGuard::g_doEquipCallerAddr        = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kDoEquipCallerID);
	EquipGuard::g_expectedDoEquipAddr      = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kDoEquipTargetID);
	EquipGuard::g_doUnequipCallerAddr      = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kDoUnequipCallerID);
	EquipGuard::g_expectedDoUnequipAddr    = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kDoUnequipTargetID);
	EquipGuard::g_reapplyCaller1Addr       = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kReapplyArmorCaller1ID);
	EquipGuard::g_reapplyCaller2Addr       = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kReapplyArmorCaller2ID);
	EquipGuard::g_expectedReapplyArmorAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kReapplyArmorTargetID);

	// Resolve Layer 4 IDs
	EquipGuard::g_expected1016586Addr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kUiActiveEffect1016586ID);
	std::size_t resolvedLayer4Callers = 0u;
	for (std::size_t i = 0u; i < EquipGuard::Offsets::kUiActiveEffect1016586Callers.size(); ++i) {
		EquipGuard::g_layer4CallerAddrs[i] =
			EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kUiActiveEffect1016586Callers[i].callerID);
		if (EquipGuard::g_layer4CallerAddrs[i] != 0u) {
			++resolvedLayer4Callers;
		}
	}
	EquipGuard::g_hasMgefKwCallerAddr   = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kHasMgefKwCallerID);
	EquipGuard::g_expectedHasMgefKwAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kHasMgefKwTargetID);
	EquipGuard::g_wornHasKwCallerAddr   = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kWornHasKwCallerID);
	EquipGuard::g_expectedWornHasKwAddr = EquipGuard::g_addrLib.Resolve(EquipGuard::Offsets::kWornHasKwTargetID);

	spdlog::info(
		"Resolved Layer 1 IDs | SpaceshipPerkVtbl=+0x{:X} (ID {}) ReceiveEvent=+0x{:X} (ID {})",
		rva(EquipGuard::g_shipPerkVtblAddr),
		EquipGuard::Offsets::kSpaceshipPerkVtblID,
		rva(EquipGuard::g_expectedShipPerkReceiveAddr),
		EquipGuard::Offsets::kSpaceshipPerkReceiveEventID);
	spdlog::info(
		"Resolved Layer 2 IDs | 99398=+0x{:X} 99410=+0x{:X} 97759=+0x{:X} TaskQueueDrain(99961)=+0x{:X} ApplyPerk=+0x{:X} RemovePerk=+0x{:X} OnPerkChanged=+0x{:X}",
		rva(EquipGuard::g_drainCaller1Addr),
		rva(EquipGuard::g_drainCaller2Addr),
		rva(EquipGuard::g_drainCaller3Addr),
		rva(EquipGuard::g_expectedTaskQueueDrainAddr),
		rva(EquipGuard::g_applyPerkAddr),
		rva(EquipGuard::g_removePerkAddr),
		rva(EquipGuard::g_expectedOnPerkChangedAddr));
	spdlog::info(
		"Resolved Layer 3 IDs | BasicEventHandler::SpellCastVtbl=+0x{:X} (ID {}) ReceiveEvent=+0x{:X} (ID {}) GetFormByID=+0x{:X} (ID {})",
		rva(EquipGuard::g_vtblAddr),
		EquipGuard::Offsets::kBasicEventHandlerSpellCastVtblID,
		rva(EquipGuard::g_expectedReceiveAddr),
		EquipGuard::Offsets::kBasicEventHandlerReceiveEventID,
		rva(getFormAddr),
		EquipGuard::Offsets::kTESFormGetFormByID);
	spdlog::info(
		"Resolved Outer Equip IDs | 101544=+0x{:X} DoEquip=+0x{:X} 101545=+0x{:X} DoUnequip=+0x{:X} 101864=+0x{:X} 101933=+0x{:X} 101865=+0x{:X}",
		rva(EquipGuard::g_doEquipCallerAddr),
		rva(EquipGuard::g_expectedDoEquipAddr),
		rva(EquipGuard::g_doUnequipCallerAddr),
		rva(EquipGuard::g_expectedDoUnequipAddr),
		rva(EquipGuard::g_reapplyCaller1Addr),
		rva(EquipGuard::g_reapplyCaller2Addr),
		rva(EquipGuard::g_expectedReapplyArmorAddr));
	spdlog::info(
		"Resolved Layer 4 IDs | 1016586=+0x{:X} callers={}/12 (87934=+0x{:X}) 65299=+0x{:X} 96671=+0x{:X} 65300=+0x{:X} 63619=+0x{:X}",
		rva(EquipGuard::g_expected1016586Addr),
		resolvedLayer4Callers,
		rva(EquipGuard::g_layer4CallerAddrs[0]),
		rva(EquipGuard::g_hasMgefKwCallerAddr),
		rva(EquipGuard::g_expectedHasMgefKwAddr),
		rva(EquipGuard::g_wornHasKwCallerAddr),
		rva(EquipGuard::g_expectedWornHasKwAddr));

	const auto handle = a_sfse->GetPluginHandle();

	// Allocate 768-byte branch trampoline (256 baseline + 512 Layer 4 headroom) while SFSE's branch pool is open.
	constexpr std::size_t kTrampolineCapacity = 768u;
	if (const auto* rawTramp = static_cast<const SFSE::detail::SFSETrampolineInterface*>(
			a_sfse->QueryInterface(SFSE::LoadInterface::kTrampoline));
	    rawTramp != nullptr && rawTramp->AllocateFromBranchPool != nullptr) {
		if (void* mem = rawTramp->AllocateFromBranchPool(handle, kTrampolineCapacity); mem != nullptr) {
			SFSE::GetTrampoline().set_trampoline(mem, kTrampolineCapacity);
			spdlog::info("EquipGuard: allocated {}-byte trampoline from SFSE branch pool (0x{:X}).", kTrampolineCapacity, reinterpret_cast<std::uintptr_t>(mem));
		}
	}
	if (SFSE::GetTrampoline().empty()) {
		SFSE::GetTrampoline().create(kTrampolineCapacity);
		spdlog::info("EquipGuard: allocated {}-byte standalone trampoline via VirtualAlloc.", kTrampolineCapacity);
	}

	if (const auto* rawMsg = static_cast<const SFSE::detail::SFSEMessagingInterface*>(
			a_sfse->QueryInterface(SFSE::LoadInterface::kMessaging));
	    rawMsg != nullptr && rawMsg->RegisterListener != nullptr) {
		if (rawMsg->RegisterListener(handle, "SFSE", reinterpret_cast<void*>(&EquipGuard::OnSFSEMessage))) {
			spdlog::info("EquipGuard: registered SFSE kPostLoad listener.");
		} else {
			spdlog::error("EquipGuard: failed to register SFSE messaging listener.");
			return false;
		}
	} else {
		spdlog::error("EquipGuard: SFSEMessagingInterface unavailable.");
		return false;
	}

	return true;
}

BOOL WINAPI DllMain(HINSTANCE a_inst, DWORD a_reason, LPVOID a_reserved)
{
	(void)a_inst;
	(void)a_reserved;
	if (a_reason == DLL_PROCESS_DETACH) {
		EquipGuard::g_samplerStop.store(true, std::memory_order_release);
	}
	return TRUE;
}
