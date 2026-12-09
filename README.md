# EquipGuard

**Gear Swap Freeze Fix & Passive Ability `OnSpellCast` Storm Guard for Starfield (`1.16.244.0+`)**

EquipGuard is a standalone native SFSE plugin that eliminates multi-second main-thread gear-swap freezes, inventory UI active-effect hitching, and passive-ability `OnSpellCast` Papyrus storms across vanilla and modded load orders.

## What It Fixes

In Starfield `1.16.244.0+`, equipping or unequipping armor triggers cascading C++ and UI re-evaluations across worn perks, ship/crew abilities, active effects, and condition predicates. EquipGuard resolves all four root causes using Format-5 Address Library (`REL::ID`) resolution with zero hardcoded RVAs:

- **Layer 1 - Spaceship Crew-Perk Guard + Cached Entry Point `0xEF` Fallback**: Hooks `SpaceshipEventHandler::ReceiveEvent(PerkChanged::Event*)` (`REL::ID(465787)` slot `1`) and immediately returns `kContinue` for non-crew perks that do not modify ship Entry Point `0xEF` (`239`), eliminating `28+` redundant ship/crew ability teardowns per gear swap while preserving crew and modded ship perks.
- **Layer 2 - Task-Queue Drain Scope Coalescer**: Wraps `TaskQueueDrain` (`ADDRLIB_99961`, all 3 verified callsites) and intercepts `Actor::OnPerkChanged` (`ADDRLIB_101223`) behind an all-or-nothing runtime opcode/target safety gate. Collapses repeated resistance and `ActiveEffect::CheckResistance` sweeps during a gear swap into a single UAF-safe FormID-resolved flush at drain exit.
- **Layer 3 - Passive `OnSpellCast` Papyrus Event Filter**: Hooks `GameScript::BasicEventHandler`'s `BSTEventSink<TESSpellCastEvent>` vtable slot `1` (`REL::ID(465422)`) to suppress passive `Ability` (`0x04`), `Disease` (`0x01`), `Addiction` (`0x0A`), and `Constant Effect` (`0x00`) `OnSpellCast` Papyrus storms and coalesce same-frame duplicate active cast bursts (`uBurstWindowMs = 50`).
- **Layer 4 - Inventory/UI ActiveEffect Condition Memoization & Burst Cache**: Wraps UI/HUD `ActiveEffect` projection (`ADDRLIB_1016586`, all 12 verified callsites) with zero-staleness thread-local scoped memoization for `HasMagicEffectKeyword` (`ADDRLIB_96671`) and `WornHasKeyword` (`ADDRLIB_63619`), plus an epoch-invalidated burst cache (`uUiActiveEffectCacheMs = 100`) invalidated immediately on equip, unequip, drain flush, or perk change.
- **Zero Save Dependency**: Pure C++ SFSE plugin with no `.esm` plugin, no hardcoded FormIDs, and no third-party runtime DLL dependencies. Safe to install or uninstall mid-playthrough.

## Requirements

- **Starfield** `1.16.244.0+`
- **Starfield Script Extender (SFSE)** `0.2.21+`
- **Address Library for SFSE Plugins** (Format 5)

## Installation

Download the latest release archive from [GitHub Releases](https://github.com/kalgsto/Starfield-EquipGuard/releases) (source repository: [kalgsto/Starfield-EquipGuard](https://github.com/kalgsto/Starfield-EquipGuard)) and install it with your mod manager (Vortex or Mod Organizer 2), or extract manually so the files land at:

```text
<Starfield>\Data\SFSE\Plugins\EquipGuard.dll
<Starfield>\Data\SFSE\Plugins\EquipGuard.ini
```

If `EquipGuard.ini` is missing on launch, EquipGuard auto-generates a default configuration file in the same folder.

## Configuration (`EquipGuard.ini`)

Edit `Data\SFSE\Plugins\EquipGuard.ini` and restart Starfield to apply changes.

| Section | Key | Default | Description |
| --- | --- | --- | --- |
| `[General]` | `bEnabled` | `true` | Master enable switch; `false` passes all events straight through. |
| `[EquipFreezeFix]` | `bGuardSpaceshipPerkChanged` | `true` | Layer 1: skip redundant ship/crew rebuilds on non-crew `PerkChanged::Event`. |
| `[EquipFreezeFix]` | `bCheckEntryPointEF` | `true` | Layer 1: scan & cache perk entries once per FormID for Entry Point `0xEF` (`239`). |
| `[EquipFreezeFix]` | `bCoalesceEquipPerkUpdates` | `true` | Layer 2: coalesce `Actor::OnPerkChanged` across main-thread task-queue drain passes (`ADDRLIB_99961`). |
| `[UiActiveEffectCache]` | `bEnableUiActiveEffectMemo` | `true` | Layer 4: enable scoped condition memoization and burst caching inside UI/HUD `ActiveEffect` projection (`ADDRLIB_1016586`). |
| `[UiActiveEffectCache]` | `uUiActiveEffectCacheMs` | `100` | Layer 4: burst cache window in milliseconds (clamped `0..1000`; `0` disables burst caching while keeping scoped memoization). |
| `[Filters]` | `bFilterPassiveSpellTypes` | `true` | Layer 3: suppress `OnSpellCast` for `Ability` (`0x04`), `Disease` (`0x01`), and `Addiction` (`0x0A`) spells. |
| `[Filters]` | `bFilterConstantEffectSpells` | `true` | Layer 3: suppress `OnSpellCast` for `Constant Effect` (`0x00`) `SpellItem` forms. |
| `[Filters]` | `bCoalesceDuplicateBursts` | `true` | Layer 3: drop duplicate active `(caster, spellFormID)` dispatches inside `uBurstWindowMs`. |
| `[Filters]` | `uBurstWindowMs` | `50` | Layer 3: duplicate burst coalescing window in milliseconds (clamped `5..1000`). |
| `[Logging]` | `bVerboseLogging` | `false` | Log every suppressed and allowed event individually. |
| `[Logging]` | `uSummaryLogIntervalEvents` | `2500` | Log aggregate counters every N events (`0` disables, else clamped `50..100000`; Layer 1 summaries are also rate-limited to at most once every 10 seconds). |
| `[Diagnostics]` | `bProfileEquipMs` | `false` | Opt-in QPC micro-profiler (`[PROF]` lines); completely bypassed when `false`. |
| `[Diagnostics]` | `bHitchSampler` | `false` | Opt-in equip-window main-thread hitch sampler; background thread is not spawned when `false`. |

## Logs

EquipGuard writes its log to:

```text
Documents\My Games\Starfield\SFSE\Logs\EquipGuard.log
```

With default settings, the log records startup configuration, resolved Address Library IDs, hook installation & runtime safety-gate verdicts, first suppression/coalesce/memoization proofs, and periodic aggregate counters.

## Building from Source

Requires Visual Studio 2022 (MSVC x64 C++23), CMake 3.30+, Ninja, and `VCPKG_ROOT` configured with CommonLibSF dependencies (`vcpkg.json`).

```powershell
cmake --preset build-release
cmake --build --preset release --clean-first
```

## License

Licensed under the [GNU General Public License v3.0 or later](LICENSE) with the CommonLibSF [Modding & GPL-3.0 Linking Exceptions](EXCEPTIONS).
