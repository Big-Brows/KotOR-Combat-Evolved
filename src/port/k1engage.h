#pragma once
class CSWGuiMainInterface;
class CSWSObject;
class CSWSCreature;
class CSWCArea;
class CSWCCreature;
class CResRef;
class CSWGuiScene;
struct CCAppearanceInfo;
bool K1EngageSandboxAppearance(CSWCCreature* actor,CCAppearanceInfo* appearance);
bool K1EngageCloseSandboxMenu();
void K1EngageRequestSandboxMenu();
void K1EngageReleaseHeldInput();
// Sandbox-only, directional target policy; does not change saved factions.
bool K1EngageSandboxBlocksPlayerTarget(unsigned long long attacker,unsigned long long target);
class CSWPlayerControl;
class CSWCameraOnAStick;
class Gob;
class Part;
struct Vector;
class CAurScene;
class CAurCamera;
class CSWBehaviorCameraCombat;
class CGameEffect;
void K1EngageTagMeleeDamage(unsigned long long attacker,unsigned long long target,CGameEffect* effect);
void K1EngageContactEffectQueued(unsigned long long attacker,unsigned long long target,CGameEffect* effect);
void K1EngageContactDamageApplied(CSWSCreature* target,CGameEffect* effect,int damage);
void K1EngageFatalMeleeDamage(CSWSCreature* target,CGameEffect* effect);
const char* K1EngageDismemberModel(CSWCCreature* actor,const CResRef& original,int slot);

bool K1EngageEnabled();
// Extra integer on native damage effects emitted by weapon attacks.
constexpr int k1WeaponDamageIndex=22;
constexpr int K1ArmorReductionPercent(int defense) {
    return defense<15?0:defense>=31?50:10+5*((defense-15)/2);
}
constexpr int K1ArmorDamage(int damage,int defense) {
    return damage>0?damage-int(static_cast<long long>(damage)*K1ArmorReductionPercent(defense)/100):damage;
}
void K1EngagePreloadNavigation(CSWCArea* area);
void K1EngageUnloadNavigation(unsigned long long areaId);
bool K1EngageArenaLoadoutActive();
bool K1EngageEnemyAIActive(unsigned long long target);
bool K1EngageEnemyNativeControl(CSWSCreature* enemy);
bool K1EngageEnemyCanReposition(unsigned long long enemy);
void K1EngageEnemyRepositioned(unsigned long long enemy);
bool K1EngageEnemyFacesSwing(CSWSCreature* enemy);
bool K1EngageUseBodyRig(CSWCCreature* actor,const CResRef& original);
const char* K1EngageBodyRigResource(CSWCCreature* actor,const CResRef& original);
void K1EngageBeforeBodyUnload(CSWCCreature* actor);
bool K1EngageOwnsEnemy(unsigned long long serverId);
bool K1EngageEnemyMovementOwned(unsigned long long serverId);
bool K1EngageOwnsNpcGait(CSWCCreature* owner);
bool K1EngageEnemyForceWalk(unsigned long long serverId);
bool K1EngageIsAjuntaPall(CSWSCreature* actor);
bool K1EngageEnemyAttack(CSWSCreature* enemy,unsigned long long target);
float K1EngageEnemyMeleeRange(CSWSCreature* enemy);
bool K1EngageEnemyHasClearShot(CSWSCreature* enemy,CSWSObject* target);
bool K1EngageActive();
bool K1EngageEngaged();
bool K1EngagePlanning();
bool K1EngagePauseInput(bool engageFromPlanning = false);
float K1EngagePlanningTurn();
float K1EngageCameraDelta(float delta);
constexpr float K1EngagePlanningSpeed = .005f;
bool K1EngageForceWalk();
bool K1EngageMouse(bool left, bool down);
void K1EngageUpdate(float delta);
void K1EngageDetected(bool automatic=false);
void K1EngageSuspend();
void K1EngageEndForScene();
void K1EngageQueueArenaRoundEnd(CSWSCreature* victim, CSWSCreature* attacker);
bool K1EngageEnter();
bool K1EngageTryDisengage();
bool K1EngageCancelQueuedActions();
bool K1EngageMayClearCombat();
void K1EngageHud(CSWGuiMainInterface* hud);
void K1EngageHudDestroyed(CSWGuiMainInterface* hud);
bool K1EngageOwnsPlayer(unsigned long long serverId);
bool K1EngageBlocksNativePlayerAttack(unsigned long long id);
bool K1EngageHoldNativeAction(unsigned long long serverId, int action);
bool K1EngageFastUtility(CSWSCreature* actor);
bool K1EngageProtectForceCast(CSWSCreature* actor);
void K1EngageUtilityCompleted(CSWSCreature* actor);
bool K1EngageCanMovePastCombatMarker(CSWSCreature* actor);
bool K1EngageIncomingMelee(CSWSCreature* attacker, CSWSObject* target);
bool K1EngageSandboxCreature(unsigned long long actorId);
bool K1EngageFastSandboxCreature(unsigned long long actorId);
bool K1EngageSandboxMelee(CSWSCreature* actor);
void K1EngageStartSandboxMelee(CSWSCreature* actor,CSWSCreature* target,int swingMs);
bool K1EngageIncomingContact(CSWSCreature* attacker, CSWSObject* target);
bool K1EngageBlocksMelee(unsigned long long attacker, unsigned long long target);
bool K1EngageGuardContact(unsigned long long attacker,unsigned long long target);
void K1EngagePoiseDamaged(CSWSObject* target);
// Negative for every model except the HUD's independently owned weapon previews.
int K1EngagePoiseBladePercent(Gob* model);
// Screen-space emitter/tip for the double-blade HUD preview only.
bool K1EngagePoiseBladeRange(Part* part,float& baseX,float& tipX);
// Preview-only whole solid-sword crop; keeps the hilt at zero poise.
bool K1EngagePoiseSolidRange(Part* part,float& leftX,float& rightX);
// Apply a solid sword's local blade roll after the native attachment refresh.
bool K1EngageAlignSword(Gob* weapon);
// Presentation adjustment for the HUD staff hilt only; excludes blade draws.
bool K1EngagePoiseHiltScale(Part* part,Vector& scale);
// Blade-local translation following the HUD hilt's adjusted emitter anchor.
bool K1EngagePoiseBladeOffset(Part* part,Vector& offset);
void K1EngageModelProbe(CSWGuiScene& scene);
void K1EngageKey(int scancode, bool down);
void K1EngageCycleStance();
bool K1EngageRangedGait(const CSWCCreature* actor);
bool K1EngageLook(int dx, int dy);
void K1EngageControllerAxes(float forward,float right,float lookX,float lookY,
                           float seconds,bool lock,unsigned long long target);
void K1EngageControllerGuard(bool held);
bool K1EngageControllerAttack(bool held);
bool K1ControllerWalk();
bool K1ControllerCombatInput();
bool K1ControllerAbilityInput();
bool K1ControllerHudNavigation();
bool K1ControllerPointerActive();
enum K1ControllerButton : unsigned {
    K1PadConfirm=0x1, K1PadCancel=0x2, K1PadQueueAbility=0x4, K1PadParty=0x8,
    K1PadGuard=0x40, K1PadAttack=0x80,
    K1PadUp=0x100, K1PadDown=0x200, K1PadLeft=0x400, K1PadRight=0x800,
    K1PadWalk=0x200000, K1PadSlowTime=0x400000,
    K1PadView=0x100000,
};
bool K1EngageControl(CSWPlayerControl* control, float delta);
bool K1EngageCamera(CSWCameraOnAStick* camera);
bool K1EngageSuppressEdgeCamera(int edgeX,int edgeY,bool validPointer);
bool K1EngageCamera(CSWBehaviorCameraCombat* camera);
void K1EngageRestoreCameraTarget(CAurCamera* camera);
void K1EngagePresentCamera(CAurCamera* camera, float delta);
bool K1EngageOwnsAnimation(Gob* model);
void K1EngagePreparePose(Gob* model);
void K1EngageRestoreUtilityPose(Gob* model);
void K1EngagePose(Gob* model, float delta);
void K1EngageAfterSceneRender(CAurScene* scene);
void K1EngageRenderSaberMarks(CAurScene* scene);
