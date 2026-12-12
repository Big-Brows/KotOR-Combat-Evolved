// Focused changed-contract checks; never replay the whole NPC catalog.
void NpcCombatPolicyProbeTick() {
    static int phase=0,ticks=0;static unsigned long long witness=OBJECT_INVALID;
    static std::string original;static int playerHp=0;
    if(phase<0 || !std::getenv("K1_ENGAGE_NPC_POLICY_TEST"))return;
    auto* player=ServerActor();auto* app=g_pAppManager->m_pClientExoApp;
    auto* server=g_pAppManager->m_pServerExoApp;
    const bool story=std::getenv("K1_ENGAGE_STORY")!=nullptr;
    if(!player || !player->GetArea() || !app->GetModule() || app->m_pInternal->m_bAreaNotReadyToDisplay || (!story && !sandboxReady))return;
    ++ticks;
    auto finish=[&](bool pass,const char* reason){
        fprintf(stderr,"K1_NPC_COMBAT_POLICY_%s reason=%s\n",pass?"PASS":"FAIL",reason);
        if(FILE* f=fopen("npc-policy-input.txt","w")){fputs("quit:0\n",f);fclose(f);}phase=-1;
    };
    if (story && std::getenv("K1_STORY_DIALOG_TEST")) {
        static unsigned long long traskId=OBJECT_INVALID;
        auto* gui=app->GetInGameGui();
        if (phase==0 && ticks>=30) {
            auto* area=static_cast<CSWSArea*>(player->GetArea());
            CSWSCreature* trask=nullptr;
            for (int i=0;i<area->m_aObjectsByX.m_count;++i) {
                auto* actor=server->GetCreatureByGameObjectID(area->m_aObjectsByX.m_pArray[i]);
                if (IsTrask(actor)) {trask=actor;break;}
            }
            if (!trask || !trask->StartDialog(player->m_objectId,CExoString(""),0)) {
                finish(false,"trask_dialog_start");return;
            }
            traskId=trask->m_objectId;
            phase=20;ticks=0;
        }
        if (phase==20 && gui->m_nGlobalDialogState && gui->m_dialogInputActive) {
            auto* trask=server->GetCreatureByGameObjectID(traskId);
            if (!trask || CompanionCombatActive(trask) || K1EngageBlocksNativePlayerAttack(player->m_objectId)) {
                finish(false,"dialogue_combat_ownership");return;
            }
            if(ticks>=60) {
                fprintf(stderr,"K1_STORY_DIALOG_NATIVE_OWNERSHIP_PASS\n");
                trask->StopDialog();
                phase=21;ticks=0;
            }
        }
        if (phase==21 && ticks>30 && !gui->m_nGlobalDialogState && !gui->m_dialogInputActive)
            finish(true,"trask_dialog_released");
        else if (ticks>500)
            finish(false,"trask_dialog_timeout");
        return;
    }
    if (story && std::getenv("K1_STORY_BASH_TEST")) {
        static unsigned long long doorId=OBJECT_INVALID;
        static short startingHp=0;
        static int originalPlot=0;
        if (doorId==OBJECT_INVALID) {
            auto* area=static_cast<CSWSArea*>(player->GetArea());
            CSWSDoor* door=nullptr;
            Vector approach;
            float best=9999.f;
            for (int i=0;i<area->m_aObjectsByX.m_count;++i) {
                auto* object=server->GetGameObject(area->m_aObjectsByX.m_pArray[i]);
                auto* candidate=object?object->AsSWSDoor():nullptr;
                if (!candidate || candidate->m_bStatic || candidate->GetDead() || !candidate->m_bLocked) continue;
                const Vector point=candidate->GetNearestActionPoint(player->m_position,0);
                const float distance=magnitude(point-player->m_position);
                if (distance<best && area->PositionWalkable(point)) {
                    best=distance;door=candidate;approach=point;
                }
            }
            if (!door || !EquipFixtureSaber(player)) {finish(false,"bash_fixture");return;}
            doorId=door->m_objectId;
            startingHp=door->GetCurrentHitPoints(0);
            originalPlot=door->m_bPlot;
            door->m_bPlot=0; // Endar Spire's test-save doors are quest protected.
            player->ClearAllActions(1);
            player->SetPosition(approach,0,0,0);
            app->SetAutoPaused(0,0);
            app->SetPausedByCombat(0,0,0);
            if (!player->AddAttackActions(doorId,0,1,0,0,0,0,1,SERVER_ANIMATION_ATTACK,1500,1,0,0,4,0)) {
                door->m_bPlot=originalPlot;
                finish(false,"bash_queue");return;
            }
            fprintf(stderr,"K1_STORY_BASH_BEGIN hp=%d range=%g\n",startingHp,best);
            ticks=0;
            return;
        }
        auto* object=server->GetGameObject(doorId);
        auto* door=object?object->AsSWSDoor():nullptr;
        if (door && door->GetCurrentHitPoints(0)<startingHp) {
            fprintf(stderr,"K1_STORY_BASH_PASS hp_before=%d hp_after=%d\n",startingHp,door->GetCurrentHitPoints(0));
            door->m_bPlot=originalPlot;
            finish(true,"native_door_attack");
        } else if (ticks>650) {
            if (door) door->m_bPlot=originalPlot;
            finish(false,"bash_no_damage");
        }
        return;
    }
    if(phase==0) {
        for(int hp:{1,49,50,74,75,1000}) {
            const int cap=hp<50?60:hp<75?80:100,parry=hp<50?10:hp<75?15:20;
            const auto policy=NpcHpPolicy(hp);MeleePoise p;p.capacity=policy.poise;p.percent=p.capacity-1;
            p.wasEligible=true;p.nextTick=1;
            if(policy.poise!=cap || policy.parry!=parry || policy.stance!=0 || AdvancePoiseRegeneration(p,10000000,false,true)!=1 || p.percent!=cap ||
               AdvancePoiseRegeneration(p,20000000,false,true)!=0){finish(false,"tier_or_regeneration_cap");return;}
            p.percent=cap-1;RewardParryPoise(p,10);if(p.percent!=cap){finish(false,"parry_reward_cap");return;}
            p.percent=0;RecoverBrokenPoise(p,20000001);if(p.percent!=25){finish(false,"recovery");return;}
        }
        struct Case {const char* alias;int cap,parry,stance;};
        const Case cases[]={
            {"k1n45d3eedf72d4",80,15,2},{"k1n40897c9408e8",80,15,1},{"k1ne0668c2cdf2c",100,25,2},
            {"k1n8d8b6170eb87",100,35,1},{"k1n8de7837209da",100,30,0},{"k1n795eeb2d530e",100,25,0},
            {"k1n96e8066a4cba",100,20,0},{"k1n7a5c25458f9f",100,35,2},{"k1n81c8e53eacf3",60,10,1},
            {"k1nd0fe2c97b8e7",100,25,0},{"k1n725d1d4fb4e7",60,10,0}};
        C2DA table(CResRef("k1npccombat"),0);if(!table.Load2DArray()){finish(false,"policy_table");return;}
        for(const auto& c:cases) {
            std::unique_ptr<CSWSCreature> actor(new CSWSCreature(OBJECT_INVALID,0));
            if(!actor->LoadFromTemplate(CResRef(c.alias),0)){finish(false,"fixture_load");return;}
            const int hp=actor->GetMaxHitPoints(0),force=actor->GetMaxForcePoints(),feats=actor->m_pStats->m_feats.m_count;
            auto p=NpcCombatPolicy(actor.get());ConfigureNpcPoise(actor.get());
            if(p.poise!=c.cap || p.parry!=c.parry || p.stance!=c.stance || NpcParryPercent(actor.get())!=c.parry ||
               meleePoise[actor->m_objectId].percent!=c.cap){finish(false,"native_override_or_initial_capacity");return;}
            int successes=0;for(int roll=1;roll<=100;++roll)successes+=NpcParryRollPasses(c.parry,roll);
            if(successes!=c.parry){finish(false,"parry_probability");return;}
            const int attempts=meleePoise[actor->m_objectId].parryAttempts;
            const bool first=NpcContactParry(actor.get(),10001,player->m_objectId);
            if(NpcContactParry(actor.get(),10001,player->m_objectId)!=first || meleePoise[actor->m_objectId].parryAttempts!=attempts+1){finish(false,"cached_parry_roll");return;}
            CExoString source,module;
            for(int i=0;i<table.m_nRows;++i){CExoString alias;table.GetCExoStringEntry(i,CExoString("alias"),&alias);if(!_stricmp(alias.CStr(),c.alias)){
                table.GetCExoStringEntry(i,CExoString("source"),&source);table.GetCExoStringEntry(i,CExoString("module"),&module);break;}}
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE"),source);
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE_MODULE"),module);
            p=NpcCombatPolicy(actor.get());
            if(p.parry!=c.parry || p.stance!=c.stance || !NativeConfiguredNpc(actor.get())){finish(false,"story_source_identity");return;}
            CResGFF saved;CResStruct top;
            if(!saved.CreateGFFFile(&top,CExoString("UTC "),CExoString("V3.2")) || !actor->SaveCreature(&saved,&top)){finish(false,"native_save");return;}
            std::unique_ptr<CSWSCreature> loaded(new CSWSCreature(OBJECT_INVALID,0));
            if(!loaded->LoadCreature(&saved,&top,1)){finish(false,"native_reload");return;}
            const auto restored=NpcCombatPolicy(loaded.get());
            if(loaded->m_scriptVars.GetString(CExoString("K1_ENGAGE_SOURCE"))!=source ||
               loaded->m_scriptVars.GetString(CExoString("K1_ENGAGE_SOURCE_MODULE"))!=module ||
               restored.poise!=c.cap || restored.parry!=c.parry || restored.stance!=c.stance ||
               loaded->GetMaxHitPoints(0)!=hp || loaded->GetMaxForcePoints()!=force || loaded->m_pStats->m_feats.m_count!=feats){finish(false,"serialized_policy_and_native_stats");return;}
            actor->m_scriptVars.DestroyString(CExoString("K1_ENGAGE_SOURCE"));
            actor->m_scriptVars.DestroyString(CExoString("K1_ENGAGE_SOURCE_MODULE"));
            const auto legacy=NpcCombatPolicy(actor.get(),module.CStr());
            if(!legacy.matched || legacy.parry!=c.parry || legacy.stance!=c.stance){
                auto* r=actor->m_pInventory->GetItemInSlot(CSWInventory::SLOT_RIGHTWEAPON);auto* l=actor->m_pInventory->GetItemInSlot(CSWInventory::SLOT_LEFTWEAPON);
                fprintf(stderr,"K1_NPC_POLICY_LEGACY_DETAIL alias=%s module=%s tag=%s hp=%d level=%d gender=%d cls=%d right=%d left=%d matched=%d parry=%d stance=%d\n",c.alias,module.CStr(),actor->m_sTag.CStr(),actor->GetMaxHitPoints(0),actor->m_pStats->GetLevel(0),actor->m_pStats->m_nGender,actor->m_pStats->GetClass(0),r?int(r->m_baseItem):-1,l?int(l->m_baseItem):-1,legacy.matched,legacy.parry,legacy.stance);
                finish(false,"old_save_loadout_identity");return;
            }
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE"),source);
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE_MODULE"),module);
            if((actor->m_appearance.m_headId==68 && (!RedNpc(actor.get()) || StaffNpc(actor.get()) || DualNpc(actor.get()))) ||
               (std::string(c.alias)=="k1n8de7837209da" && (!StaffNpc(actor.get()) || RedNpc(actor.get()) || BlueNpc(actor.get())))){
                finish(false,"compatible_stance_priority");return;
            }
            meleePoise.erase(actor->m_objectId);meleePoise.erase(loaded->m_objectId);
            fprintf(stderr,"K1_NPC_POLICY_CASE_PASS alias=%s cap=%d parry=%d stance=%d serialized=1 native_stats=1\n",c.alias,c.cap,c.parry,c.stance);
        }
        fprintf(stderr,"K1_NPC_POLICY_COMPONENT_PASS boundaries=6 sources=11 serialization=11 legacy=11 module_collision=1\n");
        if(story) {
            auto actor=std::make_unique<CSWSCreature>(OBJECT_INVALID,0);
            CExoString source("sta_45darthmalak");
            CExoString sourceModule("STA_M45AD");
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE"),source);
            actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE_MODULE"),sourceModule);
            const auto& tuning=NamedTuning(actor.get());
            if(tuning.poise!=150 || tuning.parry!=60 || tuning.speed!=120 || tuning.stance!=1) {
                finish(false,"named_story_policy");return;
            }
            actor->m_bInParty=1;
            if(NamedTuning(actor.get()).poise!=-1){finish(false,"party_story_policy");return;}
            fprintf(stderr,"K1_STORY_NAMED_POLICY_PASS actor=malak cap=150 parry=60 speed=120 party_excluded=1\n");
            phase=10;ticks=0;return;
        }
        SandboxToggle();phase=1;ticks=0;return;
    }
    if(phase==1 && ticks>=3) {
        if(!sandboxPanel){finish(false,"menu_open");return;}
        auto* p=sandboxPanel;p->SelectFaction(3);
        int type=-1;for(int i=0;i<int(p->browser[3].types.size());++i)if(p->browser[3].types[i].label=="Dark Jedi (Lightsaber)")type=i;
        if(type<0){finish(false,"menu_type");return;}p->SelectType(type);p->variant=2;p->UpdatePreview();
        if(p->combatStance!=2){finish(false,"menu_blue_default");return;}
        p->variant=3;p->UpdatePreview();if(p->combatStance!=1){finish(false,"menu_red_default");return;}
        p->Click(&p->buttons[K1SandboxPanel::CombatRight]);
        p->Click(&p->buttons[K1SandboxPanel::Team]);
        if(p->combatStance!=2){finish(false,"manual_stance_alignment");return;}
        SandboxToggle();phase=2;ticks=0;return;
    }
    if(phase==2 && ticks>=3){SandboxToggle();phase=3;ticks=0;return;}
    if(phase==3 && ticks>=3){
        if(!sandboxPanel || sandboxPanel->variant!=3 || sandboxPanel->combatStance!=2){finish(false,"menu_memory");return;}
        auto* panel=sandboxPanel;panel->Click(&panel->buttons[K1SandboxPanel::Spawn]);
        auto* spawned=server->GetCreatureByGameObjectID(lastSandboxSpawn);
        if(!spawned || !NativeSandboxActor(spawned) || !BlueNpc(spawned) || meleePoise[spawned->m_objectId].capacity!=80 || NpcParryPercent(spawned)!=15){finish(false,"manual_stance_spawn");return;}
        const auto id=spawned->m_objectId;
        sandboxActors.erase(id);sandboxNativeActors.erase(id);sandboxStances.erase(id);sandboxAppearances.erase(id);sandboxForces.erase(id);meleePoise.erase(id);
        spawned->RemoveFromArea(0);delete spawned;
        fprintf(stderr,"K1_NPC_POLICY_MENU_PASS defaults=blue,red manual_blue=1 alignment=1 reopen=1 spawn=1 cap=80 parry=15\n");
        SandboxToggle();finish(true,"tiers_overrides_serialization_menu");return;
    }
    if(phase==10) {
        if(K1EngageArenaLoadoutActive() || !NpcCombatAreaActive() || sandboxSession){finish(false,"story_not_arena");return;}
        if(!EquipFixtureSaber(player) || !K1EngageEnter()){if(ticks<60)return;finish(false,"story_engage");return;}
        playerHp=player->GetCurrentHitPoints(0);
        auto* actor=new CSWSCreature(OBJECT_INVALID,0);
        if(!actor->LoadFromTemplate(CResRef("k1n81c8e53eacf3"),0)){delete actor;finish(false,"story_witness");return;}
        CExoString source("c_gammorean");
        CExoString sourceModule("global");
        actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE"),source);
        actor->m_scriptVars.SetString(CExoString("K1_ENGAGE_SOURCE_MODULE"),sourceModule);
        for(int i=0;i<14;++i)actor->m_scripts[i]=""; // Suppress only this throwaway witness's scripts.
        Vector forward=normalize(player->m_orientation);Vector spawn=player->m_position+forward*2.f;
        auto* area=static_cast<CSWSArea*>(player->GetArea());
        if(!area->PositionWalkable(spawn)){delete actor;finish(false,"story_witness_space");return;}
        actor->m_bCommandable=1;actor->m_bPassiveAttackBehaviour=0;
        actor->m_bMin1HP=1; // A native gunner may also engage the temporary melee witness.
        actor->SetOrientation(forward*-1.f);actor->AddToArea(area,spawn.x,spawn.y,spawn.z,1,1);
        server->GetFactionManager()->GetFaction(1)->AddMember(actor->m_objectId,0);
        actor->AddToVisibleList(player->m_objectId,1,0,0,0);player->AddToVisibleList(actor->m_objectId,1,0,0,0);
        witness=actor->m_objectId;phase=11;ticks=0;return;
    }
    if(phase==11) {
        auto* actor=server->GetCreatureByGameObjectID(witness);auto it=npcPlayback.find(witness);
        if(actor && it!=npcPlayback.end() && it->second.requested && it->second.red && it->second.serial>=1 && it->second.bladeSamples>0) {
            if(!K1EngageEnemyAIActive(player->m_objectId) || sandboxNativeActors.count(witness) || NpcParryPercent(actor)!=10 || meleePoise[witness].capacity!=60){finish(false,"story_live_policy");return;}
            original=it->second.nativeResource;
            actor->m_bPassiveAttackBehaviour=1;actor->m_bCommandable=0;actor->ClearAllActions(1);
            phase=12;ticks=0;return;
        }
        if(ticks>900){finish(false,"story_native_admission");return;}
    }
    if(phase==12 && ticks>=3) {
        auto* actor=server->GetCreatureByGameObjectID(witness);auto* client=actor?actor->GetClientCreature():nullptr;
        auto* body=client?client->GetModel(CSWCAnimBase::ANIM_MODEL_BODY,1):nullptr;
        if(!actor || !body || !body->m_pModel || _stricmp(body->m_pModel->m_szName,original.c_str()) || npcPlayback.count(witness)){
            finish(false,"story_native_restore");return;
        }
        meleePoise.erase(witness);actor->RemoveFromArea(0);delete actor;
        fprintf(stderr,"K1_STORY_COMBAT_PASS module=%s native_source=1 red_stance=1 cap=60 parry=10 swing=1 restore=1 no_arena_loadout=1\n",app->GetModule()->m_sModuleName.CStr());
        finish(true,"story_native_combat");
    }
}
