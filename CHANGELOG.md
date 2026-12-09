# Changelog

All notable changes to EquipGuard are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [v1.0.0] - 2026-12-08

### Added
- **Layer 1 (`[EquipFreezeFix]` `bGuardSpaceshipPerkChanged`, `bCheckEntryPointEF`)**: Guard `SpaceshipEventHandler::ReceiveEvent(PerkChanged::Event*)` (`REL::ID(465787)` slot `1` -> `ADDRLIB_119815`) to skip redundant ship/crew ability teardowns on non-crew perks while caching per-FormID Entry Point `0xEF` (`239`) scans so modded ship perks pass through, with summary logging defaulted to `uSummaryLogIntervalEvents = 2500` and rate-limited to at most once every 10 seconds.
- **Layer 2 (`[EquipFreezeFix]` `bCoalesceEquipPerkUpdates`)**: Coalesce repeated `Actor::OnPerkChanged` (`ADDRLIB_101223`) rebuilds across main-thread `TaskQueueDrain` passes (`ADDRLIB_99961`, all 3 safety-gated callsites) into a single UAF-safe FormID-resolved flush at drain exit.
- **Layer 3 (`[Filters]` `bFilterPassiveSpellTypes`, `bFilterConstantEffectSpells`, `bCoalesceDuplicateBursts`, `uBurstWindowMs`)**: Filter passive `Ability` (`0x04`), `Disease` (`0x01`), `Addiction` (`0x0A`), and `Constant Effect` (`0x00`) `OnSpellCast` Papyrus storms on `GameScript::BasicEventHandler` (`REL::ID(465422)` slot `1` -> `ADDRLIB_119271`) and coalesce same-frame duplicate active cast bursts.
- **Layer 4 (`[UiActiveEffectCache]` `bEnableUiActiveEffectMemo`, `uUiActiveEffectCacheMs`)**: Memoize `HasMagicEffectKeyword` (`ADDRLIB_96671`) and `WornHasKeyword` (`ADDRLIB_63619`) inside UI/HUD `ActiveEffect` projection (`ADDRLIB_1016586`, all 12 safety-gated callsites) with an epoch-invalidated burst cache cleared immediately on equip, unequip, drain flush, or perk change.
- **Production Configuration & Opt-In Diagnostics (`EquipGuard.ini`)**: Ship zero-overhead production defaults (`[Diagnostics]` `bProfileEquipMs = false`, `bHitchSampler = false`) with background sampler thread creation and QPC profiler timers completely bypassed when disabled, plus execution-gated `[PROF] Layer4 1016586` logging (`exec % 25 == 0` or `execMs > 25.0`) when profiling is enabled.
