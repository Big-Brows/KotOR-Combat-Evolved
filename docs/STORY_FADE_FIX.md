# Story fade clock fix

The local combat planning override used a 0.005 world/animation clock even
during native conversations. After a nonlethal arena victory, the engine
released active combat into planning while the announcer ran `k_ptar_fade3`.
Its four-second delayed fade-in then needed roughly 800 real seconds; its
queued conversation resume was slowed as well. Audio and GUI fading used a
different clock, explaining the audible game behind an apparently stuck screen.

`CClientExoAppInternal::SetGameSpeed` now applies planning slowdown only to
ready gameplay with game input and no conversation, held dialogue fade,
active global fade or obscuring global fade. Native transitions retain their
requested speed, including the interval after dialogue ends but before the
delayed fade-in. Normal planning returns to 0.005 when the scene is clear.
No quest scripts, game assets, hard-coded arena timer or fade timeout changed.

The installed Steam K1 module-script audit read 10,863 NCS resources with no
parser failures. It found 372 fade-out scripts and 191 dialogue-node callers.
Eighteen scripts in thirteen areas combine conversation pause, fade-out,
DelayCommand and fade-in in the same script:

| Area | Scripts with that pattern |
| --- | --- |
| Dantooine Courtyard | `k_pdan_tomb01` |
| Dantooine Matale Grounds | `k_pdan_leave` |
| Kashyyyk, Worrroznor's Home | `k_pkas_jaarakdie`, `k_pkas_jaarakfre`, `k_pkas_trial` |
| Leviathan Command Deck | `k_plev_injoffic1` |
| Yavin Station | `yav50_trand101`, `yav50_trand205` |
| Taris North Apartments | `k_ptar_partyover` |
| Taris Upper City Cantina | `k_ptar_fade3` (shared arena victory sequence) |
| Taris Undercity | `k_ptar_villeave` |
| Taris Davik's Estate | `k_ptar_davslav02` |
| Taris Black Vulkar Base | `k_ptar_racecs0` |
| Taris Hidden Bek Base | `k_ptar_racecs1`, `k_ptar_zaerrace` |
| Tatooine Dune Sea | `k_ptat_bribegamm`, `k_ptat_forcegamm` |
| Unknown World Temple Exterior | `k_punk_temple08` |

These are potential occurrences, not claims of observed failures at every
location. They all use the corrected engine clock path; no individual resource
patches are needed. The wider audit includes other fade scripts that can share
the same clock problem even when pause/resume lives in a different resource.

Installed-data verification used a cloned compact Taris save, the owned native
victory dialogue and scripts, and planning active before the conversation.
The pre-fix replay stayed black with the native conversation paused and two
queued actions. The fixed replay ran twice in one session: the screen cleared
in 5.900 seconds each time, the conversation ended, and planning slowdown
returned. This exercises the victory handoff; a fresh player-controlled fight,
the other complete quest sequences, and an original-executable
comparison were **not tested**.

Reproduce the focused fixture from the checkout root in PowerShell:

```powershell
& platforms/out/arena-blackout/run.ps1 -Name verified -InputPlan '100:key:40;650:key:40;760:key:40;1500:key:40;1610:key:40;2100:quit:0'
```

Expected and observed: two `K1_STORY_FADE_PASS` lines, each with dialogue ended,
fade clear and planning clock restored. The opt-in fixture changes quest flags
only in its unsaved test process. Its runner checks an isolated save alias and
reuses the compact assets through a local junction.

Evidence: ignored `platforms/out/arena-blackout/INDEX.md`, `verified.log`,
`planning-before.log`, `planning-after.log`, `caller-audit.json` and
`affected-areas.txt`. The audit covers installed module archives, not all
possible third-party override scripts. The fix applies to their shared clock too.
