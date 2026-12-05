// Opt-in installed-data checks for native sandbox templates and body handoffs.
// No saves, quest scripts, combat stat changes or original-data writes.
void NamedNpcSpawnProbeTick() {
    static std::vector<std::pair<int,int>> variants;
    static size_t index=0;
    static bool done=false;
    static unsigned long long live=OBJECT_INVALID;
    static int ticks=0;
    static std::set<std::string> checkedBodies;
    if(done || !sandboxReady)return;
    const bool spiritOnly=std::getenv("K1_AJUNTA_TEST") != nullptr;
    if(variants.empty()) {
        LoadSandboxNativeCatalog();
        SandboxSetAi(false);
        for(const auto& faction:SandboxBrowser())for(const auto& type:faction.types) {
            if(type.group<0)continue;
            for(const auto& variant:type.variants)
                if(variant.source>=0 && sandboxNativeGroups[type.group].variants[variant.source].named &&
                   (!spiritOnly || sandboxNativeGroups[type.group].label=="Spirit of Ajunta Pall"))
                    variants.emplace_back(type.group,variant.source);
        }
    }
    if(index==variants.size() || (spiritOnly && !variants.empty())) {
        if(spiritOnly || (index && std::getenv("K1_NAMED_TUNING_TEST"))) {
            static unsigned long long spiritId=OBJECT_INVALID;
            static Vector origin;
            static int forceTicks=0;
            static int deathTicks=0;
            auto* server=g_pAppManager->m_pServerExoApp;
            auto* player=ServerActor();
            if(spiritId==OBJECT_INVALID) {
                if(spiritOnly && !EquipFixtureWeapon(player,"g_w_blstrpstl001")) {
                    fprintf(stderr,"K1_NAMED_TUNING_FAIL probe blaster equip\n");done=true;return;
                }
                SandboxSetAi(true);
                for(const auto& selection:variants) {
                    if(sandboxNativeGroups[selection.first].label!="Spirit of Ajunta Pall")continue;
                    CExoString message;
                    auto* spirit=SandboxSpawn(0,false,message,selection.first,selection.second,true);
                    if(spirit){spiritId=spirit->m_objectId;origin=spirit->m_position;}
                    break;
                }
                if(spiritId==OBJECT_INVALID){fprintf(stderr,"K1_NAMED_TUNING_FAIL spirit spawn\n");done=true;}
                return;
            }
            auto* spirit=server->GetCreatureByGameObjectID(spiritId);
            if(deathTicks) {
                if (!spirit) {
                    fprintf(stderr,"K1_AJUNTA_DEATH_PASS removed=1\n");done=true;
                } else if (++deathTicks>900) {
                    fprintf(stderr,"K1_NAMED_TUNING_FAIL spirit removal\n");done=true;
                }
                return;
            }
            if(!spirit || magnitude(spirit->m_position-origin)>.01f || ++forceTicks>1000) {
                const auto state=sandboxActors.find(spiritId);
                fprintf(stderr,"K1_NAMED_TUNING_FAIL stationary spell casts ticks=%d displacement=%g casts=%u\n",
                        forceTicks,spirit?magnitude(spirit->m_position-origin):-1.f,
                        state==sandboxActors.end()?0:state->second.forceCasts);done=true;return;
            }
            if(spiritOnly && forceTicks==1) {
                bool shield=false;
                for(int i=0;i<spirit->m_visualEffects.m_count;++i)
                    shield |= spirit->m_visualEffects.m_pArray[i]->m_nVisualEffectId==VFX_DUR_SHIELD_BLUE_02;
                auto* stun=new CGameEffect(1);
                stun->m_subType=CSWSEffectListHandler::EFFECT_SETSTATE;
                stun->SetInteger(0,EFFECT_STATE_STUNNED);
                stun->SetInteger(1,1);
                stun->m_durationTypeBits=CGameEffect::DURATION_TYPE_TEMPORARY;
                stun->m_fDuration=2.f;
                stun->SetCreator(player->m_objectId);
                stun->m_spellId=FORCE_POWER_FORCE_WAVE;
                const auto status=spirit->m_nState;
                spirit->ApplyEffect(stun,0,1);
                if(!shield || spirit->m_nState!=status) {
                    fprintf(stderr,"K1_NAMED_TUNING_FAIL shield=%d Force immunity=%d\n",shield,spirit->m_nState==status);done=true;return;
                }
                fprintf(stderr,"K1_AJUNTA_SHIELD_IMMUNITY_PASS\n");
            }
            if(spiritOnly && K1EngagePlanning()) K1EngageEnter();
            if(sandboxActors.at(spiritId).forceCasts<2) {
                if(!player->GetDead())player->SetCurrentHitPoints(player->GetMaxHitPoints(0));
                return;
            }
            fprintf(stderr,"K1_NAMED_TUNING_FORCE_PASS casts=%u stationary=1\n",sandboxActors.at(spiritId).forceCasts);
            if(spiritOnly) {
                auto* lethal=new CGameEffect(1);
                lethal->m_subType=CSWSEffectListHandler::EFFECT_DAMAGE;
                lethal->m_durationTypeBits=CGameEffect::DURATION_TYPE_INSTANTANEOUS;
                lethal->SetCreator(player->m_objectId);
                lethal->SetNumIntegers(22);
                for (int i=0;i<15;++i) lethal->SetInteger(i,-1);
                lethal->SetInteger(7,5000);
                lethal->SetInteger(14,5000);
                lethal->SetInteger(19,1);
                lethal->SetInteger(20,1);
                lethal->SetInteger(21,1);
                spirit->ApplyEffect(lethal,0,0);
                deathTicks=1;
                return;
            }
            SandboxSetAi(false);
        }
        if(index && std::getenv("K1_NAMED_NPC_WRIST_TEST")) {
            const int result=NpcDismemberProbeTick();
            if(result==0)return;
            if(result<0){done=true;return;}
        }
        fprintf(stderr,"K1_NAMED_NPC_SPAWN_%s count=%zu bodies=%zu\n",index?"PASS":"FAIL",index,checkedBodies.size());
        done=true;return;
    }
    const int group=variants[index].first,variant=variants[index].second;
    auto fail=[&](const char* reason) {
        fprintf(stderr,"K1_NAMED_NPC_SPAWN_FAIL label=%s reason=%s\n",sandboxNativeGroups[group].label.c_str(),reason);
        done=true;
    };
    if(live==OBJECT_INVALID) {
        CExoString message;
        auto* actor=SandboxSpawn(0,false,message,group,variant,true);
        if(!actor){fail(message.CStr());return;}
        live=actor->m_objectId;ticks=0;return;
    }
    auto* actor=g_pAppManager->m_pServerExoApp->GetCreatureByGameObjectID(live);
    if(!actor){fail("spawned actor disappeared");return;}
    auto* client=actor->GetClientCreature();
    auto* body=client?client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1):nullptr;
    if(!body || !body->m_pModel){if(++ticks>180)fail("body did not replicate");return;}
    if(std::getenv("K1_NAMED_TUNING_TEST")) {
        const auto& tuning=NamedTuning(actor);
        const auto policy=NpcCombatPolicy(actor);
        const auto& poise=meleePoise.at(live);
        if(poise.capacity!=policy.poise || poise.percent!=policy.poise) {fail("initial named poise");return;}
        if(tuning.defaultSword && !NativeNpcMeleeEquipped(actor)){fail("named fallback sword");return;}
        if(tuning.forceOnly && (NativeNpcRightItem(actor) || actor->GetItemRepository(1)->ItemListGetCount() ||
           !actor->m_pStats->m_classInfo[0].m_knownSpells[0].Contains(FORCE_POWER_FORCE_STORM))) {
            fail("unarmed Force loadout");return;
        }
        fprintf(stderr,"K1_NAMED_TUNING_CASE alias=%s poise=%d parry=%d stance=%d speed=%d recovery=%d clash=%d ammo=%d tick=%lld\n",
            sandboxNativeGroups[group].variants[variant].creature.c_str(),policy.poise,NpcParryPercent(actor),
            sandboxStances.at(live),tuning.speed,tuning.recovery,tuning.clash,tuning.ammo,tuning.ammoTick);
    }
    if(std::getenv("K1_MALAK_GUARD_TEST") && IsMalak(actor)) {
        if(!RedNpc(actor) || !NativeNpcMeleeEquipped(actor)){fail("Malak Red stance or saber missing");return;}
        auto& npc=npcPlayback[live];npc.id=live;npc.owner=client;npc.body=body;
        npc.red=true;npc.nativeResource=body->m_pModel->m_szName;
        if(!SwapNpcRig(npc,true) || npc.malakGuard.empty() || !ApplyStaffGuard(npc.body,false,npc.malakGuard)) {
            fail("Malak native lightsaber idle unavailable");return;
        }
        fprintf(stderr,"K1_MALAK_GUARD_PASS source=%s clip=g2r1 joints=%zu rig=%s\n",
            sandboxNativeGroups[group].variants[variant].source.c_str(),npc.malakGuard.size(),npc.body->m_pModel->m_szName);
        auto* chest=npc.body->GetPart(const_cast<char*>("torsoUpr_g"));
        npc.direction=3;
        auto* swing=const_cast<char*>(NpcAttackClip(npc,false));
        if(!chest || !npc.body->PlayAnimation(swing,0,AnimRun::kAnimNoBlendIn,0.f)) {
            fail("Malak swing sample unavailable");return;
        }
        MaintainSaberCombat(client);
        auto* weapon=client->GetModel(CSWCAnimBase::ANIM_MODEL_RIGHT_ITEM_BODY,1);
        auto* attachment=weapon && weapon->m_pBehavior?
            static_cast<CAurBehaviorAttach*>(weapon->m_pBehavior->AsBehaviorAttach()):nullptr;
        if(!attachment){fail("Malak saber attachment unavailable");return;}
        weapon->m_nLastAnimateTick=-1;weapon->Animate(.5f);
        float time=0,length=0,drop=0;
        npc.body->GetAnimation(swing,&time,&length);
        const Vector forward(std::cos(npc.facingYaw),std::sin(npc.facingYaw),0.f);
        for(float fraction:{.15f,.25f,.35f,.45f,.55f,.65f,.75f,.85f}) {
            npc.body->Reset();npc.body->SetAnimationTime(swing,length*fraction);
            npc.body->m_nLastAnimateTick=-1;npc.body->Animate(.000001f);
            Vector pivot,base,before,after;Quaternion rotation;
            chest->GetWorld(pivot,rotation);
            attachment->UpdateGobPosition();
            if(!Blade(client,base,before)){fail("Malak blade unavailable");return;}
            PitchMalakSwing(npc.body,npc.facingYaw);
            attachment->UpdateGobPosition();
            if(!Blade(client,base,after)){fail("Malak pitched blade unavailable");return;}
            fprintf(stderr,"K1_MALAK_SWING_SAMPLE phase=%.2f reach=%.3f drop=%.3f\n",fraction,dot(before-pivot,forward),before.z-after.z);
            if(dot(before-pivot,forward)<=.05f)continue;
            drop=std::max(drop,before.z-after.z);
        }
        if(drop<.02f){fail("Malak forward swing did not lower the blade");return;}
        fprintf(stderr,"K1_MALAK_SWING_PITCH_PASS clip=%s blade_drop=%.3f\n",swing,drop);
        if(!SwapNpcRig(npc,false)){fail("Malak native body restore failed");return;}
        npcPlayback.erase(live);
    }
    if(std::getenv("K1_ENGAGE_NPC_CUT_TEST")) {
        const char* native=body->m_pModel->m_szName;
        if(checkedBodies.insert(native).second && !RecordNpcDismemberWitness(actor,group,variant)) {
            fprintf(stderr,"K1_NAMED_NPC_MISSING_CUT body=%s\n",native);
            fail("missing dismemberment coverage");return;
        }
        if(NativeNpcMeleeEquipped(actor)) {
            const auto previous=sandboxStances[live];
            for(int stance=0;stance<3;++stance) {
                sandboxStances[live]=stance;
                if(!NpcRigResource(body->m_pModel->m_szName,actor)) {
                    fprintf(stderr,"K1_NAMED_NPC_MISSING_RIG body=%s stance=%d\n",body->m_pModel->m_szName,stance);
                    fail("missing melee rig");return;
                }
            }
            sandboxStances[live]=previous;
        }
    }
    const auto id=actor->m_objectId;
    sandboxActors.erase(id);sandboxNativeActors.erase(id);sandboxStances.erase(id);meleePoise.erase(id);
    actor->RemoveFromArea(0);delete actor;
    live=OBJECT_INVALID;
    ++index;
}
bool NativeNpcSkinBindsValid(Gob* body) {
    // Validate the inverse binds actually consumed by renderer/contact skinning.
    // Finite deformed vertices alone do not catch a translated chest.
    std::vector<Part*> joints;
    auto collect=[&](auto&& self,Part* p)->void {
        if(!p || p->m_pNode->m_pTree!=body->m_pModel)return;
        joints.push_back(p);
        for(int i=0;i<p->m_nChildren;++i)self(self,p->m_paChildren[i]);
    };collect(collect,body->m_pPart);
    float maximum=0,angle=0;int checked=0;
    for(auto* mesh:joints)if(mesh->AsPartSkin()) {
        auto* node=static_cast<MdlNodeSkin*>(mesh->m_pNode);
        if(node->m_nBoneCount>int(joints.size()) || node->m_lTBoneRefInv.m_count<node->m_nBoneCount ||
           node->m_lQBoneRefInv.m_count<node->m_nBoneCount)return false;
        Vector meshP;Quaternion meshQ;BindFrame(mesh,meshP,meshQ);
        for(int i=0;i<node->m_nBoneCount;++i) {
            Vector boneP;Quaternion boneQ;BindFrame(joints[i],boneP,boneQ);
            const Vector expected=Rotate(Inverse(boneQ),meshP-boneP);
            maximum=std::max(maximum,magnitude(expected-node->m_lTBoneRefInv.m_pData[i]));
            const Quaternion rotation=normalize(Inverse(boneQ)*meshQ);
            angle=std::max(angle,1.f-std::fabs(dot(rotation,normalize(node->m_lQBoneRefInv.m_pData[i]))));
            ++checked;
        }
    }
    const bool pass=checked>0 && maximum<.0002f && angle<.00001f;
    fprintf(stderr,"K1_NATIVE_NPC_SKIN_BIND_%s model=%s matrices=%d position_error=%g rotation_error=%g\n",
        pass?"PASS":"FAIL",body->m_pModel->m_szName,checked,maximum,angle);
    return pass;
}
int NativeNpcCombatProbeTick() {
    static int phase=0,ticks=0,hp=0;
    static unsigned long long id=OBJECT_INVALID;
    static Vector origin;
    static std::string native;
    ++ticks;
    auto* server=g_pAppManager->m_pServerExoApp;auto* player=ServerActor();
    if(phase==0) {
        int group=-1,variant=-1;
        for(int i=0;i<int(sandboxNativeGroups.size());++i)for(int j=0;j<int(sandboxNativeGroups[i].variants.size());++j) {
            const auto& entry=sandboxNativeGroups[i].variants[j];
            if(entry.module=="kas_m25aa_s" && entry.source=="kas25_mandalor01"){group=i;variant=j;}
        }
        if(group<0)return -1;
        SandboxSetAi(true);if(!K1EngageEnter())return -1;
        CExoString message;auto* actor=SandboxSpawn(0,false,message,group,variant,true);
        if(!actor)return -1;
        id=actor->m_objectId;origin=actor->m_position;hp=player->GetCurrentHitPoints(0);
        phase=1;ticks=0;return 0;
    }
    auto* actor=server->GetCreatureByGameObjectID(id);
    auto found=npcPlayback.find(id);
    if(!actor || player->GetDead())return -1;
    if(found!=npcPlayback.end() && found->second.requested) {
        const auto& npc=found->second;
        native=npc.nativeResource;
        const float moved=magnitude(actor->m_position-origin);
        if(npc.chainLinks>0 && npc.serial>=2 && npc.bladeSamples>0 && moved>.25f &&
           sandboxActors[id].meleeHits>0 && player->GetCurrentHitPoints(0)<hp) {
            fprintf(stderr,"K1_NATIVE_NPC_COMBAT_PASS body=%s moved=%g chains=%d hits=%u player_hp=%d/%d\n",
                native.c_str(),moved,npc.chainLinks,sandboxActors[id].meleeHits,player->GetCurrentHitPoints(0),hp);
            SandboxSetAi(false);
            auto* client=actor->GetClientCreature();auto* body=client?client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1):nullptr;
            if(!body || !body->m_pModel || _stricmp(body->m_pModel->m_szName,native.c_str()) || npcPlayback.count(id))return -1;
            sandboxActors.erase(id);sandboxNativeActors.erase(id);sandboxForces.erase(id);meleePoise.erase(id);
            actor->RemoveFromArea(0);delete actor;K1EngageTryDisengage();
            return 1;
        }
    }
    if(ticks>1200) {
        fprintf(stderr,"K1_NATIVE_NPC_COMBAT_TIMEOUT actor=%llu owned=%d hp=%d/%d native_state=%d flags=%d/%d\n",
            id,found!=npcPlayback.end(),player->GetCurrentHitPoints(0),hp,actor->m_nAIState,int(actor->m_bCommandable),int(actor->m_bPassiveAttackBehaviour));
        return -1;
    }
    return 0;
}
void NativeNpcProbeTick() {
    static int phase=0,ticks=0,group=0,variant=0,loaded=0,swapped=0,fallback=0;
    static unsigned long long live=OBJECT_INVALID;
    if(phase<0 || !sandboxReady)return;
    ++ticks;
    auto* server=g_pAppManager->m_pServerExoApp;
    auto send=[](const char* text){if(FILE* f=fopen("native-npc-input.txt","w")){fputs(text,f);fclose(f);}};
    auto fail=[&](const char* why){fprintf(stderr,"K1_NATIVE_NPC_FAIL group=%d variant=%d reason=%s\n",group,variant,why);phase=-1;send("quit:0\n");};
    if(phase==0) {
        if(ticks<30)return;
        LoadSandboxNativeCatalog();
        if(sandboxNativeGroups.empty() || nativeNpcRigs.empty()){fail("missing_catalog_or_rigs");return;}
        if(!K1EngageEnter()){fail("player_enter");return;}
        SandboxSetAi(false);
        phase=1;ticks=0;return;
    }
    if(group>=int(sandboxNativeGroups.size())) {
        const int cuts=NpcDismemberProbeTick();
        if(cuts<0){fail("npc_dismemberment");return;}if(!cuts)return;
        const int combat=NativeNpcCombatProbeTick();
        if(combat<0){fail("autonomous_combat");return;}
        if(!combat)return;
        if(!npcPlayback.empty() || !sandboxActors.empty() || !sandboxNativeActors.empty()){fail("cleanup");return;}
        fprintf(stderr,"K1_NATIVE_NPC_PASS loaded=%d swapped=%d native_fallback=%d groups=%zu rigs=%zu\n",
            loaded,swapped,fallback,sandboxNativeGroups.size(),nativeNpcRigs.size());
        phase=-1;send("quit:0\n");return;
    }
    if(phase==1) {
        CExoString message;
        auto* actor=SandboxSpawn(0,false,message,group,variant);
        if(!actor){fail("spawn");return;}
        live=actor->m_objectId;phase=2;ticks=0;return;
    }
    if(ticks<4)return;
    auto* actor=server->GetCreatureByGameObjectID(live);
    auto* client=actor?actor->GetClientCreature():nullptr;
    auto* body=client?client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1):nullptr;
    if(!actor || !client || !body || !body->m_pModel) {
        if(ticks>180)fail("replicated_native_body");return;
    }
    auto* serverWeapon=NativeNpcRightItem(actor);
    auto* clientWeapon=g_pAppManager->m_pClientExoApp->GetItemByGameObjectID(client->m_aEquippedItemIds[4]);
    const auto& entry=sandboxNativeGroups[group].variants[variant];
    if(!serverWeapon && !entry.named){fail("unarmed_template");return;}
    if(serverWeapon && (!clientWeapon || clientWeapon->GetServerItem()!=serverWeapon ||
       NpcWeaponClass(actor)==0 || NpcWeaponClass(actor)==CSWCAnimBase::WEAPON_CLASS_NATURAL)) {
        if(ticks>180)fail("replicated_native_weapon");return;
    }
    const std::string native=body->m_pModel->m_szName;
    const CResRef texture=client->GetAnimationBase()->m_resModelTexture;
    auto* head=client->GetModel(CSWCAnimBase::ANIM_MODEL_HEAD,1);
    const std::string headName=head && head->m_pModel?head->m_pModel->m_szName:"";
    const auto right=client->m_aEquippedItemIds[4],left=client->m_aEquippedItemIds[5];
    const int hp=actor->GetCurrentHitPoints(0),maxHP=actor->GetMaxHitPoints(0),force=actor->m_pStats->m_nCurrentForcePoints;
    const int appearance=actor->m_appearance.m_headId,level=actor->m_pStats->GetLevel(0);
    std::vector<unsigned short> feats;
    for(int i=0;i<actor->m_pStats->m_feats.m_count;++i)feats.push_back(actor->m_pStats->m_feats.m_pArray[i]);
    if(serverWeapon && SaberType(serverWeapon->m_baseItem) && !StaffNpc(actor) && !DualNpc(actor))sandboxStances[live]=loaded%3;
    const bool hasRig=NpcRigResource(native.c_str(),actor)!=nullptr && !body->m_pAddInModel;
    const int weapon=NpcWeaponClass(actor);
    const bool melee=Supported(client) || NativeNpcBlunt(client) || StaffNpc(actor) || DualNpc(actor);
    if(hasRig && melee) {
        if(!K1EngageEnter()){fail("pose_ownership_mode");return;}
        auto& npc=npcPlayback[live];npc.id=live;npc.owner=client;npc.body=body;npc.nativeResource=native;
        npc.position=actor->m_position;npc.staff=StaffNpc(actor);npc.dual=DualNpc(actor);
        npc.red=RedNpc(actor);npc.blue=BlueNpc(actor);
        npc.weaponClass=weapon;
        if(!SwapNpcRig(npc,true)){fail("source_handoff");return;}
        auto* source=client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1);
        if(!source || !IsSourceBody(source)){fail("source_body");return;}
        if(!NativeNpcSkinBindsValid(source)){fail("skin_bind_mismatch");return;}
        if(!RecordNpcDismemberWitness(actor,group,variant)){fail("source_cut_coverage");return;}
        const char* cuts[]={"s_top","s_tlbr","s_trbl","s_lr","s_rl","s_bltr","s_brtl"};
        for(int direction=0;direction<7;++direction) {
            npc.direction=direction;npc.redFrom=npc.red?direction:-1;npc.blueFrom=npc.blue?direction:-1;
            const char* clip=NpcAttackClip(npc,false);npc.base=clip;npc.attacking=true;
            source->PlayAnimation(nullptr,1,AnimRun::kAnimRemove,0);
            if(!source->PlayAnimation(const_cast<char*>(clip),1,AnimRun::kAnimNoBlendIn,0)){fail("attack_clip");return;}
            source->m_nLastAnimateTick=-1;source->Animate(.3f);
            std::vector<K1SaberContact::Triangle> triangles;CollisionTriangles(source,triangles);
            if(triangles.empty()){fail("posed_body_mesh");return;}
            for(const auto& t:triangles)for(const auto& p:{t.a,t.b,t.c})
                if(!K1SaberContact::Finite(p)){fail("nonfinite_pose");return;}
        }
        MaintainSaberCombat(client);
        for(int slot:{CSWCAnimBase::ANIM_MODEL_RIGHT_ITEM_BODY,CSWCAnimBase::ANIM_MODEL_LEFT_ITEM_BODY})
            if(auto* weaponBody=client->GetModel(slot,1)){weaponBody->m_nLastAnimateTick=-1;weaponBody->Animate(.5f);}
        if(npc.dual) {
            K1SaberContact::Blade a,b;
            if(!DualBlade(client,0,a) || !DualBlade(client,1,b)){fail("dual_weapon_geometry");return;}
        } else if(npc.staff) {
            if(StaffBlades(client).empty()){fail("staff_weapon_geometry");return;}
        } else {
            Vector base,tip;if(!Blade(client,base,tip) || magnitude(tip-base)<.001f){fprintf(stderr,"K1_NATIVE_WEAPON_DIAG native_blunt=%d server_base=%d client_base=%d weapon_model=%d\n",NativeNpcBlunt(client),serverWeapon->m_baseItem,clientWeapon->m_baseItem,client->GetModel(CSWCAnimBase::ANIM_MODEL_RIGHT_ITEM_BODY,1)!=nullptr);fail("single_weapon_geometry");return;}
        }
        if(!SwapNpcRig(npc,false)){fail("native_restore");return;}
        if(npc.red || npc.blue)fprintf(stderr,"K1_NATIVE_NPC_STANCE_PASS stance=%s body=%s clips=7 restored=1\n",npc.red?"Red":"Blue",native.c_str());
        npcPlayback.erase(live);++swapped;
    } else {
        ++fallback;
        // Ranged/unequipped actors deliberately retain their native controller.
        // A melee actor with an unhandled body is an implementation failure.
        if(melee && !hasRig){fail("unsupported_melee_body");return;}
    }
    body=client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1);
    head=client->GetModel(CSWCAnimBase::ANIM_MODEL_HEAD,1);
    const std::string restoredHead=head && head->m_pModel?head->m_pModel->m_szName:"";
    if(!body || !body->m_pModel || _stricmp(body->m_pModel->m_szName,native.c_str()) ||
       restoredHead!=headName || !(client->GetAnimationBase()->m_resModelTexture==texture) ||
       client->m_aEquippedItemIds[4]!=right || client->m_aEquippedItemIds[5]!=left ||
       actor->m_appearance.m_headId!=appearance || actor->GetCurrentHitPoints(0)!=hp ||
       actor->GetMaxHitPoints(0)!=maxHP || actor->m_pStats->m_nCurrentForcePoints!=force ||
       actor->m_pStats->GetLevel(0)!=level || actor->m_pStats->m_feats.m_count!=int(feats.size())){fail("native_data_or_appearance_changed");return;}
    for(int i=0;i<int(feats.size());++i)if(feats[i]!=actor->m_pStats->m_feats.m_pArray[i]){fail("feat_changed");return;}
    fprintf(stderr,"K1_NATIVE_NPC_CASE_PASS template=%s source=%s/%s body=%s weapon=%d melee=%d hp=%d level=%d force=%d feats=%zu\n",
        entry.creature.c_str(),entry.module.c_str(),entry.source.c_str(),native.c_str(),weapon,melee,hp,level,force,feats.size());
    if(!RecordNpcDismemberWitness(actor,group,variant)){fail("native_cut_coverage");return;}
    ++loaded;
    sandboxActors.erase(live);sandboxNativeActors.erase(live);sandboxForces.erase(live);meleePoise.erase(live);
    sandboxStances.erase(live);sandboxAppearances.erase(live);
    actor->RemoveFromArea(0);delete actor;live=OBJECT_INVALID;
    if(++variant>=int(sandboxNativeGroups[group].variants.size())){variant=0;++group;}
    phase=1;ticks=0;
}

void CreatureSpawnProbeTick() {
    static unsigned long long id=OBJECT_INVALID;
    static bool done=false;
    static int ticks=0;
    static unsigned long long blocksBefore=0;
    static int hpBefore=0;
    static float previousRunTime=-1.f;
    static bool runAdvanced=false;
    static Vector spawnPosition, closePosition;
    auto* player=ServerActor();
    if(done || !sandboxReady || !player)return;
    auto fail=[&](const char* reason) {
        fprintf(stderr,"K1_CREATURE_SPAWN_FAIL reason=%s\n",reason);
        done=true;
    };
    if(id==OBJECT_INVALID) {
        if(CreaturePoiseDamage("Kath Hound",0)!=10 || CreaturePoiseDamage("Kath Hound",49)!=10 ||
            CreaturePoiseDamage("Kath Hound",50)!=15 || CreaturePoiseDamage("Kath Hound",74)!=15 ||
            CreaturePoiseDamage("Kath Hound",75)!=20 || CreaturePoiseDamage("Rancor",350)!=100 ||
            CreaturePoiseDamage("Ritual Beast",332)!=35 || CreaturePoiseDamage("Terentatek",150)!=35 ||
            CreaturePoiseDamage("Wild Rancor",145)!=35 || CreaturePoiseDamage("Young Rancor",145)!=20) {
            fail("creature poise tiers or overrides");return;
        }
        LoadSandboxNativeCatalog();
        const bool droid=std::getenv("K1_DROID_MELEE_TEST")!=nullptr;
        for(const auto& faction:SandboxBrowser())if(faction.label==(droid?"Droids":"Creatures")) {
            for(const auto& type:faction.types)if(type.label==(droid?"C8-42":"Kath Hound") && !type.variants.empty()) {
                CExoString message;
                auto* creature=SandboxSpawn(0,false,message,type.group,type.variants.front().source,true);
                if(!creature){fail(message.CStr());return;}
                if(droid && NativeNpcRightItem(creature)){fail("unarmed droid equipped a weapon");return;}
                if(K1EngageFastSandboxCreature(creature->m_objectId)==droid ||
                   FastCreatureType("Gizka") || FastCreatureType("Dewback") ||
                   FastCreatureType("Bantha") || FastCreatureType("Rancor") ||
                   FastCreatureType("Wild Rancor") ||
                   std::fabs(creature->GetRunRate()-(droid?1000.f:1200.f)*creature->m_pStats->m_fRunRate*
                       creature->GetMovementRateFactor(1))>.01f) {
                    fail("creature speed or exclusions");return;
                }
                id=creature->m_objectId;
                blocksBefore=directionalParries;
                spawnPosition=creature->m_position;
                return;
            }
        }
        fail("test actor missing from catalog");
        return;
    }
    auto* creature=g_pAppManager->m_pServerExoApp->GetCreatureByGameObjectID(id);
    if(!creature || !K1EngageSandboxCreature(id) || HasMeleePoise(creature)) {
        fail("creature combat properties");return;
    }
    const auto controller=npcPlayback.find(id);
    if(controller!=npcPlayback.end()) {
        const auto& npc=controller->second;
        if(npc.nativeMelee && npc.hasMove && !npc.gunGaitClip.empty() &&
           magnitude(npc.groundVelocity)>.05f) {
            float time=0.f;
            if(npc.body->GetAnimation(const_cast<char*>(npc.gunGaitClip.c_str()),&time,nullptr)) {
                if(previousRunTime>=0.f && time>previousRunTime)runAdvanced=true;
                previousRunTime=time;
            }
        }
    }
    if(++ticks>360){fail("guarded native attack did not arrive");return;}
    if(K1EngagePlanning())K1EngageEnter();
    if(!K1EngageActive() || IsGamePaused() || !HasMeleePoise(player))return;
    player->SetOrientation(normalize(creature->m_position-player->m_position));
    state.rightHeld=hpBefore==0;
    const auto poise=meleePoise.find(player->m_objectId);
    if(poise==meleePoise.end() || poise->second.blockStarted==0)return;
    if(directionalParries!=blocksBefore || meleePoise.count(id)){fail("creature parry or poise");return;}
    if(poise->second.percent!=90){fail("test actor poise cost");return;}
    if(!hpBefore) {
        hpBefore=player->GetCurrentHitPoints(0);
        closePosition=creature->m_position;
        const auto facing=normalize(player->m_position-closePosition);
        player->SetPosition(closePosition+facing*.65f,1,1,0);
        state.rightHeld=false;
        return;
    }
    if(player->GetCurrentHitPoints(0)>=hpBefore)return;
    if(!runAdvanced || controller==npcPlayback.end() || !controller->second.gunGaitClip.empty()) {
        fail("native run did not advance or stop");return;
    }
    if(magnitude(creature->m_position-closePosition)>.1f){fail("creature backed up");return;}
    fprintf(stderr,"K1_CREATURE_PURSUIT_PASS approach_distance=%g close_attack_stationary=1 native_run=1\n",
        magnitude(closePosition-spawnPosition));
    fprintf(stderr,"K1_CREATURE_SPAWN_PASS native_guard=1 creature_poise=0 parries=0 guarded_cost=10 unguarded_cost=0 physical_damage=1 tiers=1 overrides=1\n");
    done=true;
}

void DroidGunnerProbeTick() {
    static unsigned long long id=OBJECT_INVALID;
    static bool done=false;
    static int ticks=0;
    const bool turret=std::getenv("K1_DROID_TURRET_TEST")!=nullptr;
    static Vector origin;
    const bool hk=std::getenv("K1_DROID_HK_TEST")!=nullptr;
    auto* player=ServerActor();
    if(done || !sandboxReady || !player)return;
    if(id==OBJECT_INVALID) {
        LoadSandboxNativeCatalog();
        for(const auto& faction:SandboxBrowser())if(faction.label=="Droids") {
            for(const auto& type:faction.types)if(type.label==(turret?"Blaster Turret":hk?"HK-47":"Assassin Droid") && !type.variants.empty()) {
                CExoString message;
                auto* droid=SandboxSpawn(0,false,message,type.group,(hk?type.variants.back():type.variants.front()).source,true);
                if(droid && NpcRangedEquipped(droid)) {id=droid->m_objectId;origin=droid->m_position;return;}
                fprintf(stderr,"K1_DROID_GUNNER spawn detail=%s\n",message.CStr());
            }
        }
        fprintf(stderr,"K1_DROID_GUNNER_FAIL spawn or native weapon\n");done=true;return;
    }
    if(K1EngagePlanning())K1EngageEnter();
    const auto found=npcPlayback.find(id);
    if(found!=npcPlayback.end()) {
        const auto& npc=found->second;
        if(npc.nativeGun && npc.gunAmmo<npc.gunCapacity && !npc.gunGaitClip.empty() &&
           !npc.gunPoseClip.empty() && npc.body && npc.body->m_pModel &&
           (turret ? npc.fixedDroid && !npc.navigator && !npc.hasMove &&
               magnitude(npc.owner->GetServerCreature()->m_position-origin)<.001f :
               !_stricmp(npc.body->m_pModel->m_szName,hk?"p_hk47":"c_drdassassin"))) {
            fprintf(stderr,"K1_DROID_GUNNER_PASS body=%s gait=%s attack=%s ammo=%d\n",
                npc.body->m_pModel->m_szName,npc.gunGaitClip.c_str(),npc.gunPoseClip.c_str(),npc.gunAmmo);
            done=true;return;
        }
    }
    if(++ticks>450) {
        auto* droid=g_pAppManager->m_pServerExoApp->GetCreatureByGameObjectID(id);
        fprintf(stderr,"K1_DROID_GUNNER_FAIL controller=%d ai=%x detected=%d round=%d passive=%d commandable=%d body=%d\n",
            found!=npcPlayback.end(),droid->m_nAIState,droid->HasTargetBeenDetected(player->m_objectId,1),
            droid->m_pCombatRound->m_bRoundStarted,droid->m_bPassiveAttackBehaviour,droid->m_bCommandable,
            droid->GetClientCreature()!=nullptr);
        if(found!=npcPlayback.end()) {
            const auto& npc=found->second;
            fprintf(stderr,"K1_DROID_GUNNER_DETAIL ammo=%d gait=%s attack=%s visible=%d decision=%s\n",
                npc.gunAmmo,npc.gunGaitClip.c_str(),npc.gunPoseClip.c_str(),npc.visible,npc.decision);
        }
        done=true;
    }
}

void NativeDroidSpawnProbeTick() {
    static const char* labels[]={"T3-M4","Probe Droid","Galaxy Droid","Assault Droid Mark I",
        "Assault Droid Mark II","Assault Droid Mark IV","Forge Droid Type B","Blaster Turret"};
    static size_t index=0;
    static unsigned long long live=OBJECT_INVALID;
    static int ticks=0;
    static bool done=false;
    if(done || !sandboxReady)return;
    if(index==sizeof(labels)/sizeof(labels[0])) {
        fprintf(stderr,"K1_NATIVE_DROID_SPAWN_PASS samples=%zu\n",index);
        done=true;return;
    }
    if(live==OBJECT_INVALID) {
        if(!index){LoadSandboxNativeCatalog();SandboxSetAi(false);}
        for(const auto& faction:SandboxBrowser())if(faction.label=="Droids") {
            for(const auto& type:faction.types)if(type.label==labels[index]) {
                for(const auto& variant:type.variants) {
                    if(variant.source<0 || !sandboxNativeGroups[type.group].variants[variant.source].nativeDroid)continue;
                    CExoString message;
                    auto* actor=SandboxSpawn(0,false,message,type.group,variant.source,true);
                    if(actor){live=actor->m_objectId;ticks=0;return;}
                    fprintf(stderr,"K1_NATIVE_DROID_SPAWN_DETAIL %s\n",message.CStr());
                }
            }
        }
    } else {
        auto* actor=g_pAppManager->m_pServerExoApp->GetCreatureByGameObjectID(live);
        auto* owner=actor?actor->GetClientCreature():nullptr;
        auto* body=owner?owner->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1):nullptr;
        if(body && body->m_pModel && NativeSandboxDroid(live) &&
           !K1EngageSandboxCreature(live) && !npcPlayback.count(live)) {
            fprintf(stderr,"K1_NATIVE_DROID_SPAWN_CHECK name=%s body=%s\n",labels[index],body->m_pModel->m_szName);
            actor->RemoveFromArea(0);delete actor;live=OBJECT_INVALID;++index;
            return;
        }
        if(++ticks<=180)return;
    }
    fprintf(stderr,"K1_NATIVE_DROID_SPAWN_FAIL name=%s\n",labels[index]);
    done=true;
}

void DroidPursuitProbeTick() {
    static unsigned long long live=OBJECT_INVALID;
    static Vector origin;
    static int hp=0,ticks=0;
    static float previousRunTime=-1.f;
    static bool runAdvanced=false;
    static std::string runClip;
    static bool done=false;
    auto* player=ServerActor();
    if(done || !sandboxReady || !player)return;
    if(live==OBJECT_INVALID) {
        LoadSandboxNativeCatalog();
        for(const auto& faction:SandboxBrowser())if(faction.label=="Droids") {
            for(const auto& type:faction.types)if(type.label=="Forge Droid Type B" && !type.variants.empty()) {
                CExoString message;
                auto* actor=SandboxSpawn(0,false,message,type.group,type.variants.front().source,true);
                if(actor) {
                    live=actor->m_objectId;origin=actor->m_position;hp=player->GetCurrentHitPoints(0);
                    return;
                }
            }
        }
        fprintf(stderr,"K1_DROID_PURSUIT_FAIL spawn\n");done=true;return;
    }
    if(K1EngagePlanning())K1EngageEnter();
    const auto controller=npcPlayback.find(live);
    if(controller!=npcPlayback.end()) {
        const auto& npc=controller->second;
        auto* actor=npc.owner->GetServerCreature();
        if(npc.hasMove && !npc.gunGaitClip.empty() && magnitude(npc.groundVelocity)>.05f) {
            float time=0.f;
            if(npc.body->GetAnimation(const_cast<char*>(npc.gunGaitClip.c_str()),&time,nullptr)) {
                if(runClip==npc.gunGaitClip && previousRunTime>=0.f && time>previousRunTime)
                    runAdvanced=true;
                runClip=npc.gunGaitClip;
                previousRunTime=time;
            }
        }
        if(runAdvanced && npc.gunGaitClip.empty() && npc.nativeMelee && npc.navigator && npc.pathRequests && !npc.hasMove &&
           magnitude(actor->m_position-origin)>.05f && player->GetCurrentHitPoints(0)<hp) {
            fprintf(stderr,"K1_DROID_PURSUIT_PASS native_attack=1 jka_path=%d damage=%d native_run=%s\n",
                npc.pathRequests,hp-player->GetCurrentHitPoints(0),runClip.c_str());
            done=true;return;
        }
    }
    if(++ticks>450){fprintf(stderr,"K1_DROID_PURSUIT_FAIL navigation or melee contact\n");done=true;}
}
