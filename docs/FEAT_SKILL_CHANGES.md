# Local feat and skill changes

Source audit: 2026-12-04, baseline 1308a61 plus the current local KotOR:CE work.
These are intentional PC real-time-combat changes, distinct from upstream K12.
Each family below includes its Improved/Advanced and Master versions where present.

| Feat family | Current local behavior |
| --- | --- |
| Power Attack, Improved Power Attack, Master Power Attack | Yellow stance training. Base Power Attack is granted to new Soldiers, Scouts and Scoundrels. |
| Critical Strike, Improved Critical Strike, Master Critical Strike | Red stance unlock/training. No longer unlocks or trains Purple. |
| Flurry, Improved Flurry, Master Flurry | Blue stance unlock/training. |
| Two-Weapon Fighting, Improved Two-Weapon Fighting, Master Two-Weapon Fighting | Training for dual weapons and double-bladed weapons. Soldiers start with rank I. Untrained dual weapons and double-bladed lightsabers/swords use a 40% swing rate. |
| Dueling, Improved Dueling, Master Dueling | The positive attack bonus becomes +1/+2/+3 damage for an eligible single one-handed weapon or pistol with the left hand empty. The defense benefit remains native. Soldiers do not receive an extra starting Dueling grant. |
| Weapon Focus: Blaster Pistols, Blaster Rifles, Heavy Weapons, Lightsabers, Melee Weapons | The corresponding equipped weapon's +1 attack bonus becomes +1 damage. The shared helper also covers any item assigned a focus feat. Native Grenades and Simple Weapons focus rows have the same description rewrite; those dormant rows are not new selectable feats or newly implemented grenade mechanics. |
| Improved Force Jump, Master Force Jump | Native +2/+4 attack and damage bonuses become +4/+8 damage with no positive attack bonus. Base Force Jump is not converted. |
| Rapid Shot, Improved Rapid Shot, Master Rapid Shot | Selectable rapid-fire mode, approximately 230 ms cadence and a 25% wider stationary/walking spread radius. Running uses the normal running radius. |
| Power Blast, Improved Power Blast, Master Power Blast | Selectable charged-shot mode; hold/release controls the charge and shot. |
| Sniper Shot, Improved Sniper Shot, Master Sniper Shot | Selectable aimed-shot mode, 1.7-second cadence and a 35% smaller stationary/walking spread radius. Running uses the normal running radius. |
| Jedi Defense, Advanced Jedi Defense, Master Jedi Defense | Real-time lightsaber bolt deflection. Rank I requires guard. Ranks II/III permit unguarded deflection using Force; guarded deflection uses poise. Master rank aims guarded reflections along the camera direction. |

Melee stance upgrades add 7.5% and 15% to the stance's trained base playback
rate at ranks II and III. Purple is reserved and cannot be selected, including
through the old Purple launch flag or a direct player stance selection. Its
animation assets remain intact. Quarterstaves and gaffi sticks use the staff
stance but are not included in the double-bladed untrained speed penalty.

Ranged special modes cost 5/4/2 ammunition per hand at ranks I/II/III. These
modes share player and supported companion/NPC services. Supported NPC melee
attacks still pass their learned stance feat to native damage resolution;
the player's physical contact path does not become a native feat attack.

For deflection, ordinary versus Power Blast/Sniper bolts cost 5/10 Force when
unguarded. Guard costs 5/10 poise at rank I and 3/7 at ranks II/III. Rank I
unguarded bolts are not deflected. The actual contact, resource-cost and
reflection logic remains in the existing combat service.

No skill was repurposed: Computer Use, Demolitions, Stealth, Awareness,
Persuade, Repair, Security and Treat Injury retain their native jobs. Sandbox
loadouts/probes can grant Demolitions or Treat Injury ranks; those are fixture
grants, not changes to what the skills do. Sandbox equipment permissions and
companion/loadout feat grants likewise do not give proficiency or implant feats
new meanings.

Strength and Dexterity are attributes, not skills. Separate local changes use
Strength for guard/clash poise damage and Dexterity for blaster spread, player
poise recovery and poise-break duration. Force Speed's melee playback bonus is
a power change, not a feat/skill remap.

Implementation: [combat selection, rates, ammunition and deflection](../src/game/clientcore/k1engage.cpp),
[native damage/attack bonus conversion](../src/game/servercore/nwscreaturestats.cpp),
[starting grants](../src/game/clientcore/nwccreaturestats.cpp), and
[feat description replacements](../src/game/clientcore/nwfeat.cpp).
