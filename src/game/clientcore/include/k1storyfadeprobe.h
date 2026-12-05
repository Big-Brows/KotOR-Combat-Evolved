// Opt-in installed-data replay; use only a cloned Taris save, never save this session.
void StoryFadeProbeTick() {
    if(!std::getenv("K1_STORY_FADE_TEST"))return;
    static int phase=0,frames=0,round=0;
    static long long started=0,blackAt=0;
    static bool nativeClock=false;
    if(phase<0)return;
    auto* app=g_pAppManager->m_pClientExoApp;
    auto* server=g_pAppManager->m_pServerExoApp;
    auto* player=ServerActor();auto* gui=app->GetInGameGui();
    if(!player || !player->GetArea() || !gui || !gui->m_bInitialized || app->GetAreaNotReadyToDisplay())return;
    const auto now=app->GetPauseTimer()->GetSnapshotTime();
    auto fail=[&](const char* reason){fprintf(stderr,"K1_STORY_FADE_FAIL round=%d reason=%s\n",round+1,reason);phase=-1;};
    if(phase==0) {
        if(++frames<(round?60:120) || gui->m_nGlobalDialogState || gui->IsGlobalFading())return;
        state.DetectCombat();phase=1;frames=0;return;
    }
    if(phase==1) {
        if(++frames<5)return;
        if(!K1EngagePlanning() || server->GetWorldTimer()->m_nSnapshotScale!=1){fail("initial_planning_clock");return;}
        if(_stricmp(server->GetModuleName().CStr(),"tar_m02ae")){fail("requires_taris_cantina_clone");return;}
        const auto self=server->GetModule()->FindObjectByTagOrdinal(CExoString("k_ptar_invis_speaker"),0);
        auto* object=server->GetGameObject(self);
        if(!object || !object->AsSWSObject()){fail("announcer_missing");return;}
        auto* vars=server->GetGlobalVariableTable();
        vars->SetValueBoolean(CExoString("TAR_DUELINPROGRESS"),1);
        vars->SetValueNumber(CExoString("Tar_Duel"),0);
        CExoString win("k_ptar_duelwin");
        g_pVirtualMachine->RunScript(&win,self,1);
        if(!object->AsSWSObject()->StartDialog(player->m_objectId,CExoString("tar02_duelann021"),0)){fail("native_victory_dialogue");return;}
        fprintf(stderr,"K1_STORY_FADE_START round=%d native_script=k_ptar_fade3 planning_scale=1/200\n",round+1);
        started=now;blackAt=0;nativeClock=false;phase=2;return;
    }
    if(phase==2) {
        if(gui->m_nGlobalDialogState && server->GetWorldTimer()->m_nSnapshotScale==CWorldTimer::SnapshotScaleUnit)nativeClock=true;
        if(gui->IsGlobalFadeObscuring() && !blackAt)blackAt=now;
        if(blackAt && !gui->m_nGlobalDialogState && !gui->IsGlobalFading() && !gui->IsGlobalFadeObscuring()) {
            const auto elapsed=now-blackAt;
            if(!nativeClock || elapsed>9000000 || elapsed<4000000){fail("native_fade_timing");return;}
            fprintf(stderr,"K1_STORY_FADE_CLEAR round=%d black_us=%lld native_clock=%d\n",round+1,elapsed,nativeClock);
            phase=3;frames=0;return;
        }
        if(now-started>30000000)fail("native_sequence_timeout");
        return;
    }
    if(phase==3 && ++frames>=5) {
        if(K1EngagePlanning() || K1EngageEngaged() || IsGamePaused() ||
           server->GetWorldTimer()->m_nSnapshotScale!=CWorldTimer::SnapshotScaleUnit){fail("scene_did_not_disengage");return;}
        fprintf(stderr,"K1_STORY_FADE_PASS round=%d dialogue=ended fade=clear combat=disengaged\n",++round);
        phase=round==2?-1:0;frames=0;
    }
}
