// Installed-data fixture: native arena setup and loss scripts, isolated unsaved clone only.
void StoryArenaProbeTick() {
    if(!std::getenv("K1_STORY_ARENA_TEST"))return;
    static int phase=0,frames=0;
    static unsigned long long speakerId=OBJECT_INVALID,enemyId=OBJECT_INVALID;
    static long long started=0,hitAt=0,lostAt=0;
    static bool sawDialog=false,sawBlack=false;
    if(phase<0)return;
    auto* app=g_pAppManager->m_pClientExoApp;auto* server=g_pAppManager->m_pServerExoApp;
    auto* player=ServerActor();auto* gui=app->GetInGameGui();
    if(!player || !player->GetArea() || !gui || !gui->m_bInitialized || app->GetAreaNotReadyToDisplay())return;
    const auto now=app->GetPauseTimer()->GetSnapshotTime();
    auto fail=[&](const char* reason){fprintf(stderr,"K1_STORY_ARENA_FAIL phase=%d reason=%s hp=%d\n",phase,reason,player->GetCurrentHitPoints(0));phase=-1;};
    auto* vars=server->GetGlobalVariableTable();
    int lost=0,over=0;char duel=0;
    vars->GetValueBoolean(CExoString("TAR_DUELLOST"),lost);
    vars->GetValueBoolean(CExoString("TAR_DUELOVER"),over);
    vars->GetValueNumber(CExoString("Tar_Duel"),duel);
    if(phase==0) {
        if(++frames<120 || gui->m_nGlobalDialogState || gui->IsGlobalFading())return;
        if(_stricmp(server->GetModuleName().CStr(),"tar_m02ae")){fail("requires_taris_clone");return;}
        speakerId=server->GetModule()->FindObjectByTagOrdinal(CExoString("k_ptar_invis_speaker"),0);
        enemyId=server->GetModule()->FindObjectByTagOrdinal(CExoString("deadeyedun021"),0);
        if(speakerId==OBJECT_INVALID || enemyId==OBJECT_INVALID){fail("native_actors");return;}
        vars->SetValueNumber(CExoString("Tar_Duel"),0);
        vars->SetValueBoolean(CExoString("TAR_DUELLOST"),0);
        vars->SetValueBoolean(CExoString("TAR_DUELOVER"),0);
        CExoString setup("k_ptar_duelring");g_pVirtualMachine->RunScript(&setup,speakerId,1);
        started=now;phase=1;return;
    }
    auto* enemy=server->GetCreatureByGameObjectID(enemyId);
    if(!enemy){fail("opponent_lifetime");return;}
    if(phase==1 && now-started>2000000) {
        CExoString fight("k_ptar_duelfight");g_pVirtualMachine->RunScript(&fight,speakerId,1);
        phase=2;return;
    }
    if(phase==2) {
        if(!gui->m_nGlobalDialogState && !enemy->m_pCombatRound->m_bRoundStarted) {
            if(!player->m_bMin1HP){fail("native_nonlethal_flag");return;}
            // Deliver the custom hit through the same damage-effect path even
            // when the fixture's starting weapon has no player stance rig.
            state.DetectCombat();
            player->SetCurrentHitPoints(2);
            auto* damage=new CGameEffect(1);damage->m_subType=CSWSEffectListHandler::EFFECT_DAMAGE;
            damage->m_durationTypeBits=CGameEffect::DURATION_TYPE_INSTANTANEOUS;damage->SetCreator(enemyId);
            damage->SetNumIntegers(22);for(int i=0;i<15;++i)damage->SetInteger(i,-1);
            damage->SetInteger(7,100);damage->SetInteger(14,1);damage->SetInteger(17,3);
            damage->SetInteger(19,1);damage->SetInteger(20,1);
            player->ApplyEffect(damage,0,1);
            if(player->GetCurrentHitPoints(0)!=1 || CombatDown(player)){fail("nonlethal_damage");return;}
            fprintf(stderr,"K1_STORY_ARENA_HIT hp=1 min1=%d native_round=%d end_script=%s\n",player->m_bMin1HP,enemy->m_pCombatRound->m_bRoundStarted,enemy->m_scripts[CSWSCreature::CREATURE_SCRIPT_ENDROUND].CStr());
            hitAt=now;phase=3;return;
        }
        if(now-started>12000000)fail("custom_hit_admission");
        return;
    }
    if(phase==3) {
        if(lost) {
            if(!over || duel!=0 || CombatDown(player)){fail("native_loss_flags");return;}
            fprintf(stderr,"K1_STORY_ARENA_LOSS lost=%d over=%d duel=%d elapsed_us=%lld hp=%d\n",lost,over,duel,now-hitAt,player->GetCurrentHitPoints(0));
            lostAt=now;phase=4;return;
        }
        if(now-hitAt>6000000)fail("one_hp_loss_not_signalled");
        return;
    }
    if(phase==4) {
        sawDialog=sawDialog || gui->m_nGlobalDialogState;
        sawBlack=sawBlack || gui->IsGlobalFadeObscuring();
        if(sawDialog && sawBlack && !gui->m_nGlobalDialogState && !gui->IsGlobalFading() && !gui->IsGlobalFadeObscuring()) {
            if(K1EngagePlanning() || K1EngageEngaged() || CombatDown(player)){fail("loss_handoff_not_exploration");return;}
            fprintf(stderr,"K1_STORY_ARENA_PASS lost=1 duel=0 alive=1 dialogue=ended fade=clear combat=disengaged\n");phase=-1;return;
        }
        if(now-lostAt>23000000)fail("native_loss_sequence_timeout");
    }
}
