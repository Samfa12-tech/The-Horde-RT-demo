// Included inside the Debug-only hidden campaign validator. This is a scoped
// native input/persistence harness for scripted controls.
bool HiddenRouteFilesAllowed(const std::filesystem::path& directory,bool after)
{
    unsigned sources=0,workingAuto=0;std::error_code error;
    for(const auto& item:std::filesystem::directory_iterator(directory,error)) {
        if(error || item.is_symlink(error) || error || !item.is_regular_file(error) || error)return false;
        const auto name=item.path().filename().string();
        if(name=="manifest.json" || (!gRouteNewGame && name=="slot-1-manual.hrd")){++sources;continue;}
        if(gRouteReturnRecovery && name=="slot-1-auto.hrd"){++workingAuto;continue;}
        if(name==".slot-1-manual.hrd.lock" || ((after || gRouteReturnRecovery) && name==".slot-1-auto.hrd.lock") ||
            (after && (name==".slot-2-manual.hrd.lock" || (gBellwetherPackagedPlaytest && name==".slot-2-auto.hrd.lock")))) {
            if(item.file_size(error)!=0 || error)return false;continue;
        }
        if(after && (name=="slot-1-auto.hrd" || name=="slot-2-manual.hrd" || name==kTextReportFilename ||
            name==kJsonReportFilename || name=="windows-route-validation.json" || name=="route-frames.csv" ||
            name=="route-lower.png" || name=="route-lookout.png" || name=="route-return.png" || name=="route-recovered.png"))continue;
        if(after && (gRouteKitTurnStartValidation || gRouteNaturalWalkValidation || horde::gameplay::simulation::ProductionGameSimulationConfig().companionTurnStart) && (name=="route-kit-depart-turn.png" || name=="route-kit-depart-walk.png" ||
            name=="route-kit-corner-turn.png" || name=="route-kit-corner-walk.png"))continue;
        if (after && gBellwetherPackagedPlaytest &&
            (name=="slot-2-auto.hrd" || name=="route-bellwether-tavern.png" || name=="route-bellwether-reloaded.png")) continue;
        if(after && gRouteNewGame && (name=="route-opening.png" || name=="route-keeper-defeated.png"))continue;
        return false;
    }
    return !error && sources==(gRouteNewGame?1u:2u) && (!gRouteReturnRecovery || workingAuto==1);
}

bool PrepareHiddenRouteFixture(const std::filesystem::path& directory)
{
    const std::string_view manifest=gRouteNewGame?
        "{\"evidenceClass\":\"empty profile for the scripted New Game route\"}\n":gRouteReturnRecovery?
        "{\"evidenceClass\":\"recovery of actual R3 lower-return autosave; original post-Keeper seed remains explicit\",\"record\":\"slot-1-auto.hrd\",\"sourceSha256\":\"031ced0a83a136861833ab4e9930ae6ea28c7c6e86d47c61c80ba24e8778472b\"}\n":
        "{\"evidenceClass\":\"seeded post-Keeper lower start; subsequent input-driven progression\",\"record\":\"slot-1-manual.hrd\",\"checkpoint\":\"LowerClaimed\",\"contentRevision\":1,\"hearts\":2}\n";
    if(!HiddenRouteFilesAllowed(directory,false) || !ReadHiddenLookoutManifest(directory/"manifest.json",gHiddenLookout.manifest) ||
        gHiddenLookout.manifest!=manifest)return false;
    if(!gRouteNewGame && campaign::storage::Read(directory,"slot-1-manual.hrd",gHiddenLookout.source).status!=
        campaign::storage::Status::Read)return false;
    if(gRouteReturnRecovery) {
        campaign::storage::StoredCheckpoint working;
        const auto& c=gHiddenLookout.source.checkpoint;
        if(!horde::gameplay::validation::IsRecordedR3LowerReturn(gHiddenLookout.source.encoded) ||
            campaign::storage::Read(directory,"slot-1-auto.hrd",working).status!=campaign::storage::Status::Read ||
            working.encoded!=gHiddenLookout.source.encoded || !campaign::Validate(c) || c.schema!=1 || c.contentRevision!=2 ||
            c.id!=campaign::CheckpointId::LowerClaimed || c.vitality!=2 || !c.firstAscentCompleted || !campaign::CompletedForestProgress(c.dialogue))return false;
    } else if(!gRouteNewGame) {
    // Exact exporter value: two hearts, both victories and the claim seeded;
    // ascent, reunion, proof and every forest completion flag remain unset.
    campaign::Checkpoint expected;expected.vitality=2;
    expected.dialogue.grateConsumed=expected.dialogue.rescueConsumed=true;
    std::vector<std::byte> encoded;campaign::codec::Error error{};
    if(!campaign::codec::Encode(expected,encoded,error) || encoded!=gHiddenLookout.source.encoded)return false;
    }
    gHiddenLookout.started=std::chrono::steady_clock::now();
    gHiddenLookout.initialForeground=gHiddenLookout.previousForeground=GetForegroundWindow();
    return ObserveHiddenLookoutForeground(nullptr,"route-fixture-admitted");
}

int RunHiddenRouteValidation(VulkanSurfaceContext& ctx)
{
    using namespace horde::gameplay;
    using namespace horde::gameplay::validation;
    unsigned checks=0,failures=0,frames=0;
    const bool turnStartConfigured=ctx.simulation.Snapshot().chapterCompanion.motion.turnStartEnabled;
    std::ostringstream milestones;bool hasMilestone=false;
    auto& receipt=gHiddenLookout.receipt;
    receipt<<"{\"schema\":1,\"evidenceClass\":\""<<(gRouteNewGame?
        "hidden native RT scripted New Game with ordinary combat inputs and damage enabled":gRouteReturnRecovery?
        "hidden native RT recovery and repeat ascent from actual R3 lower-return autosave; original post-Keeper seed remains explicit":
        "hidden native RT input-driven continuation from seeded post-Keeper lower checkpoint; not natural victory or physical play")<<"\",\"checks\":[";
    const auto check=[&](bool ok,const char* name){
        if(checks++)receipt<<',';if(!ok)++failures;
        receipt<<"{\"name\":\""<<name<<"\",\"pass\":"<<(ok?"true":"false")<<'}';
        std::cerr<<"HORDE_ROUTE_CHECK "<<name<<" pass="<<ok<<'\n';return ok;
    };
    const auto safe=[&](const char* stage,bool retain=true){
        return ObserveHiddenLookoutForeground(ctx.windowHandle,stage,retain) && !ctx.campaignRetirementUnproved &&
            ctx.campaignPhase!=CampaignMenu::Phase::Failed &&
            std::chrono::steady_clock::now()-gHiddenLookout.started<std::chrono::seconds(360);
    };
    const auto click=[&](int id){
        const auto control=GetDlgItem(ctx.windowHandle,id);
        if(!control || !IsWindowEnabled(control) || !(GetWindowLongPtrA(control,GWL_STYLE)&WS_VISIBLE) || !safe("route-before-command"))return false;
        SendMessageA(ctx.windowHandle,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(control));
        return safe("route-after-command");
    };
    // One owner advances four ordinary 60 Hz inputs per native rendered frame.
    // The normal platform controls must not advance this snapshot a second time.
    struct Restore {VulkanSurfaceContext& c;bool active;~Restore(){c.chapterRoundTripCaptureActive=active;}} restore{ctx,ctx.chapterRoundTripCaptureActive};
    ctx.chapterRoundTripCaptureActive=true;
    std::ofstream rows(gCampaignValidationDirectory/"route-frames.csv");
    rows<<"frame,tick,world_generation,x,y,z,grounded,modern_rules,rope_phase,exterior,stowed,proof,line,kit_grounded,kit_waypoint,boundary,boundary_revision,operation_revision,outcome,kit_x,kit_z,kit_wait,forest_night,forest_waystone,forest_clue,forest_village,hearts,lantern_high,saw_ascent,saw_pull_up,kit_turn_start,kit_motion_mode,kit_turn_phase,kit_walk_weight,player_yaw,kit_yaw,half_heart,first_guard_health,second_guard_health,keeper_health,keeper_phase,attacks,parries,dodges\n";
    const auto render=[&]{
        if(++frames>6000 || !safe("route-before-frame",false))return false;
        const auto tick=ctx.simulation.Snapshot().tickIndex;
        bool presented=false;
        if(!RenderFrame(ctx,VkClearColorValue{{0,0,0,1}},presented))return false;
        FinishGraphicsFrame(ctx,presented);ObserveCampaignPresentation(ctx,presented);
        const auto& s=ctx.simulation.Snapshot();const auto state=ctx.campaign->State();const auto& b=ctx.simulation.LatestCampaignBoundary();
        rows<<frames<<','<<s.tickIndex<<','<<s.worldRoute.generation<<','<<s.playerX<<','<<s.playerSupportWorldY<<','<<s.playerZ
            <<','<<s.playerGrounded<<','<<s.modernCombatRules<<','<<unsigned(s.rescue.phase)<<','<<s.rescue.exteriorSide
            <<','<<s.rescue.equipmentStowed<<','<<s.chapterDialogue.proofAccepted<<','<<unsigned(s.chapterDialogue.line)
            <<','<<s.chapterCompanion.grounded<<','<<s.chapterCompanion.waypoint<<','<<(b?unsigned(b->id):0)
            <<','<<ctx.simulation.CampaignBoundaryRevision()<<','<<state.operationRevision<<','<<unsigned(state.outcome)
            <<','<<s.chapterCompanion.x<<','<<s.chapterCompanion.z<<','<<unsigned(s.chapterCompanion.wait)
            <<','<<s.chapterDialogue.forestNightConsumed<<','<<s.chapterDialogue.forestWaystoneConsumed
            <<','<<s.chapterDialogue.forestClueConsumed<<','<<s.chapterDialogue.forestVillageConsumed<<','<<s.playerVitals.vitality
            <<','<<(s.interaction.heldLightPose==interactions::HeldLightPose::High)<<','<<s.rescue.sawAscent<<','<<s.rescue.sawPullUp
            <<','<<s.chapterCompanion.motion.turnStartEnabled<<','<<unsigned(s.chapterCompanion.motion.mode)
            <<','<<s.chapterCompanion.motion.turnPhase<<','<<s.chapterCompanion.locomotion.walkWeight
            <<','<<s.playerYawRadians<<','<<s.chapterCompanion.yaw<<','<<s.playerVitals.halfHeart
            <<','<<s.skeletonEnemies[0].health<<','<<s.skeletonEnemies[1].health<<','<<s.lich.health
            <<','<<unsigned(s.lich.phase)<<','<<s.lastConsumedAttackSequence
            <<','<<s.lastConsumedParrySequence<<','<<s.lastConsumedDodgeSequence<<'\n';
        if(frames%120==0)rows.flush();
        return presented && ctx.lastFramePresentation==horde::telemetry::RtPresentationOutcome::Presented &&
            s.chapterCompanion.motion.turnStartEnabled==turnStartConfigured &&
            (!turnStartConfigured || (
                (!s.rescue.exteriorSide || !s.chapterCompanion.grounded ||
                    (ctx.rtScene.ChapterCompanionPublishedMotion()==s.chapterCompanion.motion &&
                     !ctx.rtScene.ChapterActorInspectionPublishedPose())))) &&
            s.tickIndex==tick && safe("route-after-frame",false);
    };
    const auto until=[&](auto done,bool framesNeeded){
        do {if(!safe("route-owner-pump",false))return false;PumpCampaign(ctx);
            if(ctx.campaignPhase==CampaignMenu::Phase::Failed)return false;
            if(done())return true;
            if(framesNeeded){if(!render())return false;}else std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }while(safe("route-wait",false));return false;
    };
    const auto catalogue=[&]{for(const auto& e:ctx.campaign->Catalogue())if(e.status==campaign::CatalogueStatus::Checking)return false;return true;};
    const auto loadComplete=[&]{return ctx.campaignBarrier.State().phase==campaign::CampaignLoadBarrier::Phase::Complete;};
    const auto playing=[&]{return !ctx.campaignPause && !ctx.simulationPaused && !ctx.campaignMenu->Visible();};
    const auto step=[&](simulation::InputSnapshot input){
        if(input.hasAuthoritativePlayerPose ||
            (!gRouteNewGame && (input.damageEnabled || input.commands.attack || input.commands.parry || input.commands.dodge)))return false;
        input.damageEnabled=gRouteNewGame;
        input.paused=false;ctx.simulationInput=input;
        ctx.inputPublicationSequence=std::max(ctx.inputPublicationSequence,ctx.simulation.Snapshot().inputPublicationSequence)+1;
        ctx.simulation.StepFixed(input,1.f/60.f,ctx.inputPublicationSequence);
        PumpCampaign(ctx);return ctx.simulation.Snapshot().playerAlive && !ctx.campaignRetirementUnproved &&
            ctx.campaignPhase!=CampaignMenu::Phase::Failed;
    };
    const auto neutral=[&]{auto i=ctx.simulationInput;i.moveForward=i.moveStrafe=0;i.runHeld=i.crouchHeld=false;
        i.damageEnabled=gRouteNewGame;i.tutorialEnabled=false;i.hasAuthoritativePlayerPose=false;return i;};
    const auto capture=[&](const char* name){
        if(!safe("route-before-readback") || !DrainCampaignResources(ctx))return false;
        const auto p=ctx.rtFrameEvidence.PublishedStateByValue();const auto& e=p.completedEvidence;
        std::string json;horde::telemetry::RtEvidenceValidationError validation{};
        if(!p.presented || !p.hasCompletedEvidence || e.identity.submitted.frame.sceneEpoch!=p.sceneEpoch ||
            e.identity.submitted.frame.simulationTick!=ctx.simulation.Snapshot().tickIndex ||
            e.presentation.outcome!=horde::telemetry::RtPresentationOutcome::Presented ||
            e.identity.submitted.submissionSerial!=e.presentation.lastSuccessfulPresentSubmissionSerial ||
            !horde::telemetry::SerializeRtPerformanceEvidenceJson(e,json,validation))return false;
        std::string error;horde::vulkan::raytracing::PresentableTinyRtScene::StorageImageCapture image;
        if(!ctx.rtScene.CaptureStorageImage(image,error) || !WriteRgbaPng(gCampaignValidationDirectory/name,image,error))return false;
        if(hasMilestone)milestones<<',';hasMilestone=true;
        milestones<<'\"'<<name<<"\":"<<json;return safe("route-after-readback");
    };
    bool proceed=check(ctx.campaign && ctx.campaignMenu && ctx.campaignIsolated &&
        (GetWindowLongPtrA(ctx.windowHandle,GWL_EXSTYLE)&(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW))==(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW) && safe("route-entered"),
        "isolated campaign profile and hidden nonactivating native owner");
    if(proceed) {
        ApplyOverlayState(ctx);
        if(gRouteNewGame) {
            proceed=check(click(kResumeButtonId) && until(catalogue,false) &&
                click(CampaignMenu::FirstChoiceId) && until(loadComplete,true) && playing() &&
                ctx.campaign->State().activeSlot==0,
                "ordinary New Game selects an empty slot and presents the playable opening");
        } else {
            proceed=check(click(kEntryMoreButtonId) && click(kCampaignLoadButtonId) && until(catalogue,false) &&
                click(CampaignMenu::FirstChoiceId) && until(loadComplete,true) && playing(),
                "the selected slot loads and resumes through the current native menu after fresh RT presentation");
        }
    }
    if(gRouteReturnRecovery) {
        const auto& original=gHiddenLookout.source.checkpoint;
        const auto coherent=[&](bool upper){const auto& s=ctx.simulation.Snapshot();
            return s.modernCombatRules && s.playerAlive && s.playerVitals.vitality==original.vitality && s.playerGrounded &&
                s.rescue.exteriorSide==upper && !s.rescue.equipmentStowed && s.rescue.firstAscentCompleted &&
                s.rescue.claimCount==1 && s.rescue.deploymentCount==1 && s.rescue.ropeReady &&
                s.chapterDialogue.proofAccepted && !s.chapterDialogue.waitingForRaise && s.chapterDialogue.line==dialogue::Line::None &&
                s.chapterDialogue.forestNightConsumed && s.chapterDialogue.forestWaystoneConsumed &&
                s.chapterDialogue.forestClueConsumed && s.chapterDialogue.forestVillageConsumed &&
                s.chapterCompanion.grounded && s.chapterCompanion.waypoint==simulation::kWorldRoutePoints.size() &&
                (s.heldItems[1].parentMode==items::HeldItemParentMode::BodyStow)==original.swordStowed;};
        const auto originalPose=[&]{return (ctx.simulation.Snapshot().interaction.heldLightPose==interactions::HeldLightPose::High)==original.lanternHigh;};
        if(proceed)proceed=check(coherent(false) && originalPose() &&
            capture("route-lower.png"),"actual lower-return auto restores saved health held pose completed story grounded Kit and single ownership");
        PumpCampaign(ctx);
        const auto initialOperation=ctx.campaign->State().operationRevision;
        for(unsigned tick=0;tick<120 && proceed;++tick){proceed=step(neutral());if(tick%4==3 && proceed)proceed=render();}
        if(proceed)proceed=check(coherent(false) && originalPose() && ctx.campaign->State().operationRevision==initialOperation,
            "resumed lower return remains quiet and does not heal or rewrite the loaded checkpoint");
        bool issued=false,stowed=false,ascent=false,pullUp=false;unsigned ticks=0;
        while(proceed && ticks<1800 && !(ctx.simulation.Snapshot().rescue.exteriorSide && !ctx.simulation.Snapshot().rescue.equipmentStowed)) {
            for(unsigned n=0;n<4;++n){auto input=neutral();
                if(!issued && ctx.simulation.Snapshot().rescuePrompt==traversal::RescuePrompt::Climb){++input.commands.interact;issued=true;}
                proceed=step(input);++ticks;const auto& s=ctx.simulation.Snapshot();
                stowed|=s.rescue.equipmentStowed;ascent|=s.rescue.phase==traversal::Phase::Ascent;pullUp|=s.rescue.phase==traversal::Phase::PullUp;
                if(!proceed)break;
            }
            if(proceed)proceed=render();
        }
        if(proceed)proceed=check(issued && stowed && ascent && pullUp && coherent(true) && capture("route-return.png"),
            "ordinary repeated climb traverses stow ascent pull-up and grounded upper release without replay or duplicate ownership");
        if(proceed)proceed=check(originalPose(),"repeat ascent restores the prior saved lantern configuration after the already completed reunion");
        for(unsigned tick=0;tick<120 && proceed;++tick){proceed=step(neutral());if(tick%4==3 && proceed)proceed=render();}
        campaign::storage::StoredCheckpoint upper;
        if(proceed)proceed=check(until([&]{return ctx.campaign->State().outcome!=campaign::PlayOutcome::Pending;},false) &&
            ctx.campaign->State().outcome==campaign::PlayOutcome::Succeeded &&
            campaign::storage::Read(gCampaignValidationDirectory,"slot-1-auto.hrd",upper).status==campaign::storage::Status::Read &&
            upper.checkpoint.id==campaign::CheckpointId::SafeExit && upper.checkpoint.contentRevision==2 &&
            upper.checkpoint.vitality==original.vitality && upper.checkpoint.lanternHigh==original.lanternHigh &&
            campaign::CompletedForestProgress(upper.checkpoint.dialogue) && upper.encoded!=gHiddenLookout.source.encoded,
            "actual repeat ascent durably replaces only working auto with coherent upper revision two and unchanged health equipment story");
        if(proceed){const auto generation=ctx.simulation.Snapshot().worldRoute.generation;
            ShowPauseMenu(ctx,true);proceed=click(kCampaignLoadButtonId) && until(catalogue,false) && click(CampaignMenu::FirstChoiceId) && until(loadComplete,true);
            proceed=check(proceed && coherent(true) && originalPose() && ctx.simulation.Snapshot().worldRoute.generation>generation &&
                playing() && capture("route-recovered.png"),"this-run upper autosave recovers through native Load and resumes after fresh RT presentation");PumpCampaign(ctx);
        }
        if(proceed){const auto operation=ctx.campaign->State().operationRevision;
            for(unsigned tick=0;tick<120 && proceed;++tick){proceed=step(neutral());if(tick%4==3 && proceed)proceed=render();}
            proceed=check(proceed && coherent(true) && originalPose() && ctx.campaign->State().operationRevision==operation,
                "recovered repeat-ascent result remains quiet without repeated auto save healing or story restart");
        }
        if(!proceed && !failures)check(false,"bounded return recovery stopped before all stages");
        rows.flush();check(bool(rows),"bounded per-frame return recovery receipt written");
        receipt<<"],\"milestones\":{"<<milestones.str()<<"},\"count\":"<<checks<<",\"failures\":"<<failures<<",\"frames\":"<<frames
            <<",\"stagesComplete\":"<<(!failures?"true":"false")<<",\"deathRecoveryTested\":false,\"physicalPlayTested\":false,\"audioListened\":false";
        return failures?1:0;
    }
    if(proceed && gRouteNewGame) {
        const auto& state=ctx.simulation.Snapshot();
        auto input=neutral();
        unsigned ticks=0;
        const auto openingStep=[&]{
            return step(input) && (++ticks%4!=0 || render());
        };
        const auto tomb=CampaignTombInput{state,input,openingStep};
        proceed=check(state.modernCombatRules && state.playerVitals.vitality==3 &&
            state.skeletonEnemyCount==2 && !state.skeletonEnemies[0].dead && !state.skeletonEnemies[1].dead &&
            !state.lich.revealStarted && !state.rescue.claimCount && !ctx.simulation.LatestCampaignBoundary() &&
            capture("route-opening.png"),"fresh opening has two living guards and no earned campaign milestones");
        if(proceed)proceed=check(tomb.ReachGuards() && tomb.DefeatGuards() && !ctx.simulation.LatestCampaignBoundary(),
            "ordinary movement and combat defeat both waterfall guards");
        if(proceed)proceed=check(tomb.WalkTo(-31.2f,-15.2f) && tomb.DefeatKeeper() && render() &&
            state.lich.revealComplete && !ctx.simulation.LatestCampaignBoundary() && capture("route-keeper-defeated.png"),
            "ordinary combat defeats the revealed Keeper before claiming any reward");
        if(proceed)proceed=check(tomb.WalkTo(-34.f,-17.55f) && tomb.ClaimLantern(),
            "ordinary context interaction opens the chest and claims the lantern");
        // The claim starts Kit's rescue sequence. Keep ticking in the chamber
        // so the actual rope and safe boundary can become ready before loading.
        for(unsigned tick=0;proceed && !ctx.simulation.LatestCampaignBoundary() && tick<900;++tick)
            proceed=openingStep();
        campaign::storage::StoredCheckpoint lower;
        if(proceed)proceed=check(state.rescue.ropeReady && ctx.simulation.LatestCampaignBoundary() && until([&]{
                return campaign::storage::Read(gCampaignValidationDirectory,"slot-1-auto.hrd",lower).status==
                    campaign::storage::Status::Read && lower.checkpoint.id==campaign::CheckpointId::LowerClaimed &&
                    ctx.campaign->State().outcome==campaign::PlayOutcome::Succeeded;
            },false) && lower.checkpoint.defeatedGuards==3 && lower.checkpoint.keeperDefeated &&
            lower.checkpoint.lanternClaimed && lower.checkpoint.vitality==state.playerVitals.vitality &&
            lower.checkpoint.halfHeart==state.playerVitals.halfHeart && !lower.checkpoint.firstAscentCompleted,
            "the unseeded opening earns an on-disk lower checkpoint with the live combat results");
        if(proceed)proceed=check(tomb.WalkTo(-33.7f,-15.9f) && state.rescuePrompt==traversal::RescuePrompt::Climb,
            "ordinary walking reaches the deployed rope");
    }
    const auto journeyHealth=ctx.simulation.Snapshot().playerVitals;
    const auto sameHealth=[&](const auto& vitals){
        return vitals.vitality==journeyHealth.vitality && vitals.halfHeart==journeyHealth.halfHeart;
    };
    if(proceed){const auto& s=ctx.simulation.Snapshot();proceed=check(s.modernCombatRules &&
        (gRouteNewGame || (journeyHealth.vitality==2 && !journeyHealth.halfHeart)) &&
        !s.rescue.firstAscentCompleted && !s.rescue.exteriorSide && !s.chapterDialogue.proofAccepted &&
        !s.chapterDialogue.forestVillageConsumed && render() && capture("route-lower.png"),
        "lower chamber presents before the first ascent and forest progression");PumpCampaign(ctx);}
    if(proceed){
        bool issued=false;unsigned ticks=0;
        while(proceed && ticks<1800 && !(ctx.simulation.Snapshot().rescue.exteriorSide && !ctx.simulation.Snapshot().rescue.equipmentStowed)) {
            for(unsigned n=0;n<4;++n){auto input=neutral();
                if(!issued && ctx.simulation.Snapshot().rescuePrompt==traversal::RescuePrompt::Climb){++input.commands.interact;issued=true;}
                proceed=step(input);++ticks;if(!proceed)break;
            }
            if(proceed)proceed=render();
        }
        proceed=check(proceed && issued && ctx.simulation.Snapshot().rescue.firstAscentCompleted &&
            ctx.simulation.Snapshot().rescue.exteriorSide && !ctx.simulation.Snapshot().rescue.equipmentStowed,
            "ordinary context interaction and current fixed steps finish first rope ascent");
    }
    ChapterRoundTripProbe probe;bool endpoint=false,endpointSaved=false,returningFromBasin=false;unsigned quietTicks=0;
    std::array<bool,4> kitViews{};
    if(proceed)proceed=check(probe.Start(ctx.simulation.Snapshot()),"existing input-only route driver admits the actually reached low-lantern upper state");
    while(proceed && probe.Phase()!=ChapterProbePhase::Lower) {
        for(unsigned n=0;n<4 && probe.Phase()!=ChapterProbePhase::Lower;++n){
            auto input=neutral();
            const auto& snapshot=ctx.simulation.Snapshot();
            const bool outbound=probe.Phase()==ChapterProbePhase::Outbound;
            const bool followingBasin=outbound && snapshot.chapterCompanion.basinGuide;
            returningFromBasin |= followingBasin;
            const bool quietOutbound=!gRouteNaturalWalkValidation && outbound && snapshot.chapterDialogue.line!=dialogue::Line::None;
            const auto& boundary=ctx.simulation.LatestCampaignBoundary();
            endpoint=boundary && boundary->id==campaign::CheckpointId::ForestEndpoint;
            const bool waitEndpoint=probe.Phase()==ChapterProbePhase::Lookout && !endpoint;
            if(returningFromBasin || quietOutbound || waitEndpoint){if(++quietTicks>3000){proceed=false;break;}}
            else {quietTicks=0;input=probe.Next(snapshot,false,1,endpointSaved);}
            if(returningFromBasin) {
                // Hear the flask line at the landing, then rejoin the forest
                // path at the reunion so we do not cut across the steep bank.
                const auto mark=simulation::kWorldRoutePoints[followingBasin?2:3];
                const float dx=mark.x-snapshot.playerX,dz=mark.z-snapshot.playerZ;
                const float distance=std::hypot(dx,dz);
                input.yawRadians=std::atan2(dx,-dz);
                if(followingBasin) {
                    if(distance>2.4f)input.moveForward=std::min(distance-2.4f,1.f);
                } else if(distance>.10f)input.moveForward=std::min(distance/.20f,1.f);
                else returningFromBasin=false;
            } else if(probe.Phase()==ChapterProbePhase::Outbound) {
                // Obey the current escort rule. The generic optimization probe
                // runs ahead; here ordinary walking waits for Kit within 3 m.
                const auto& s=ctx.simulation.Snapshot();
                const float dx=s.chapterCompanion.x-s.playerX,dz=s.chapterCompanion.z-s.playerZ;
                input.runHeld=false;
                if(gRouteNaturalWalkValidation) {
                    // Ordinary look input, preserving requested WORLD movement
                    // through the same forward/strafe publication. No pose rebase.
                    const float oldYaw=input.yawRadians;
                    const float worldX=input.moveForward*std::sin(oldYaw)+input.moveStrafe*std::cos(oldYaw);
                    const float worldZ=-input.moveForward*std::cos(oldYaw)+input.moveStrafe*std::sin(oldYaw);
                    input.yawRadians=std::atan2(dx,-dz);
                    input.pitchRadians=std::clamp(std::atan2(s.chapterCompanion.y+.9f-
                        simulation::PlayerEyeWorldY(s.playerSupportWorldY),std::max(std::hypot(dx,dz),.01f)),-.55f,.25f);
                    input.moveForward=worldX*std::sin(input.yawRadians)-worldZ*std::cos(input.yawRadians);
                    input.moveStrafe=worldX*std::cos(input.yawRadians)+worldZ*std::sin(input.yawRadians);
                }
                if(!gRouteNaturalWalkValidation && std::hypot(dx,dz)>3.f && dx*std::sin(input.yawRadians)-dz*std::cos(input.yawRadians)<0)
                    input.moveForward=input.moveStrafe=0;
            }
            if(probe.Phase()==ChapterProbePhase::Failed || !step(input)){proceed=false;break;}
            // Stop at the real, quiet endpoint before return replaces its auto.
            if(endpoint && !endpointSaved)break;
        }
        if(proceed)proceed=render();
        if(proceed && (turnStartConfigured || gRouteNaturalWalkValidation) && ctx.simulation.Snapshot().chapterDialogue.proofAccepted) {
            const auto& k=ctx.simulation.Snapshot().chapterCompanion;
            const bool turn=k.motion.mode==dialogue::CompanionMotionMode::Turning && k.motion.turnPhase>=.4f;
            const bool walk=k.walking && k.locomotion.walkWeight>=.5f;
            const unsigned view=(!turnStartConfigured && gRouteNaturalWalkValidation)?
                (k.waypoint==5 && k.walking?(!kitViews[2]?2u:!kitViews[3]?3u:4u):4u):
                k.waypoint==4?(turn?0u:walk?1u:4u):
                k.waypoint==5 && walk?(!kitViews[2]?2u:!kitViews[3]?3u:4u):4u;
            constexpr std::array<const char*,4> names{{"route-kit-depart-turn.png","route-kit-depart-walk.png",
                "route-kit-corner-turn.png","route-kit-corner-walk.png"}};
            if(view<4 && !kitViews[view]) {proceed=check(capture(names[view]),"actual route turn/walk normal-actor RT witness");kitViews[view]=proceed;}
        }
        if(proceed && endpoint && !endpointSaved){
            campaign::storage::StoredCheckpoint stored;
            proceed=check(until([&]{return ctx.campaign->State().outcome!=campaign::PlayOutcome::Pending;},false) &&
                campaign::storage::Read(gCampaignValidationDirectory,"slot-1-auto.hrd",stored).status==campaign::storage::Status::Read &&
                stored.checkpoint.id==campaign::CheckpointId::ForestEndpoint && sameHealth(stored.checkpoint) &&
                campaign::CompletedForestProgress(stored.checkpoint.dialogue) && capture("route-lookout.png"),
                "actual movement fresh presented raise and quiet Kit story produce durable endpoint autosave");
            if(proceed){ShowPauseMenu(ctx,true);proceed=click(kCampaignSaveButtonId) && until(catalogue,false) &&
                click(CampaignMenu::FirstChoiceId+1) && until([&]{return ctx.campaign->State().outcome!=campaign::PlayOutcome::Pending;},false);
                campaign::storage::StoredCheckpoint manual,unchangedAuto;
                proceed=check(proceed && ctx.campaign->State().operation==campaign::PlayOperation::ManualSave &&
                    ctx.campaign->State().outcome==campaign::PlayOutcome::Succeeded && ctx.campaign->State().activeSlot==0 &&
                    campaign::storage::Read(gCampaignValidationDirectory,"slot-2-manual.hrd",manual).status==campaign::storage::Status::Read &&
                    campaign::storage::Read(gCampaignValidationDirectory,"slot-1-auto.hrd",unchangedAuto).status==
                        campaign::storage::Status::Read && unchangedAuto.encoded==stored.encoded,
                    "ordinary native Save creates endpoint manual in empty slot two and preserves slot one auto");
                if(proceed){
                    // Compare gameplay state across two independent writes. Date and
                    // durable write order belong to each destination slot.
                    manual.checkpoint.savedAtUnixSeconds=stored.checkpoint.savedAtUnixSeconds;
                    manual.checkpoint.writeSequence=stored.checkpoint.writeSequence;
                    std::vector<std::byte> normalized;
                    campaign::codec::Error error{};
                    proceed=check(campaign::codec::Encode(manual.checkpoint,normalized,error) && normalized==stored.encoded,
                        "manual and automatic lookout records preserve identical gameplay state");
                }
                if(proceed){proceed=click(CampaignMenu::BackId);PumpCampaign(ctx);proceed=proceed && click(kResumeButtonId);PumpCampaign(ctx);}
            }
            endpointSaved=proceed;
        }
    }
    if(proceed){const auto& s=ctx.simulation.Snapshot();
        proceed=check(endpointSaved && s.modernCombatRules && sameHealth(s.playerVitals) && !s.rescue.exteriorSide &&
            !s.rescue.equipmentStowed && s.rescue.sawDescent && s.rescue.sawLanding && s.rescue.claimCount==1 && s.rescue.deploymentCount==1 &&
            render() && capture("route-return.png"),"input-only forest return and real descent restore lower support and equipment without duplicate claim");
    }
    if(proceed){
        // Quiesce on the returned safe side, then recover only the endpoint
        // record written by THIS run. Loading retires the old probe generation.
        for(unsigned n=0;n<60 && proceed;++n)proceed=step(neutral());
        proceed=proceed && render() && until([&]{return ctx.campaign->State().outcome!=campaign::PlayOutcome::Pending;},false);
        campaign::storage::StoredCheckpoint returned;
        proceed=check(proceed && campaign::storage::Read(gCampaignValidationDirectory,"slot-1-auto.hrd",returned).status==campaign::storage::Status::Read &&
            returned.checkpoint.id==campaign::CheckpointId::LowerClaimed && returned.checkpoint.contentRevision==2 &&
            campaign::CompletedForestProgress(returned.checkpoint.dialogue),"actual lower return commits revision two autosave retaining completed forest story");
        const auto generation=ctx.simulation.Snapshot().worldRoute.generation;
        if(proceed){ShowPauseMenu(ctx,true);proceed=click(kCampaignLoadButtonId) && until(catalogue,false) &&
            click(CampaignMenu::FirstChoiceId+1) && until(loadComplete,true);
            const auto& s=ctx.simulation.Snapshot();
            proceed=check(proceed && s.worldRoute.generation>generation && s.modernCombatRules && sameHealth(s.playerVitals) &&
                s.playerGrounded && s.rescue.exteriorSide && s.chapterCompanion.grounded &&
                s.chapterDialogue.line==dialogue::Line::None && s.chapterDialogue.forestVillageConsumed &&
                ctx.campaign->State().activeSlot==1 && playing() && capture("route-recovered.png"),
                "this-run endpoint manual recovers through native Load and resumes after fresh RT presentation");PumpCampaign(ctx);
        }
        if(proceed){const auto operation=ctx.campaign->State().operationRevision;
            for(unsigned n=0;n<120 && proceed;++n){proceed=step(neutral());if(n%4==3 && proceed)proceed=render();}
            proceed=check(proceed && ctx.campaign->State().operationRevision==operation && !ctx.campaignPause && !ctx.simulationPaused &&
                ctx.simulation.Snapshot().chapterDialogue.line==dialogue::Line::None,"resumed endpoint stays quiet without repeated autosave or story restart");
        }
    }
    if (proceed && gBellwetherPackagedPlaytest) {
        using namespace traversal;
        const auto& state = ctx.simulation.Snapshot();
        const auto playerMark = campaign::kBellwetherCheckpointPosition;
        const auto atHearth = [&] {
            return state.playerGrounded && IsOnBellwetherTavernRoomFloor(
                state.playerX, state.playerSupportWorldY, state.playerZ) &&
                state.chapterCompanion.bellwetherArrival == dialogue::BellwetherArrivalStage::Seated &&
                state.tavernKeeper && state.tavernKeeper->stage == dialogue::TavernKeeperStage::AtHearth;
        };
        unsigned arrivalTicks = 0;
        bool assessedOnRoad = false;
        const auto arrivalStep = [&](simulation::InputSnapshot input) {
            if (!step(input)) return false;
            const auto& boundary = ctx.simulation.LatestCampaignBoundary();
            assessedOnRoad |= boundary && boundary->id == campaign::CheckpointId::ForestEndpoint &&
                boundary->bellwetherAnkleAssessed;
            return ++arrivalTicks % 10 != 0 || render();
        };
        const auto walkTo = [&](BellwetherStation target) {
            for (unsigned tick = 0; tick < 1200; ++tick) {
                const float dx = target.x - state.playerX, dz = target.z - state.playerZ;
                const float distance = std::hypot(dx,dz);
                if (distance < .135f) return true;
                auto input = neutral();
                input.yawRadians = std::atan2(dx,-dz);
                input.moveForward = std::min(distance/.20f,1.f);
                input.runHeld = true;
                if (!arrivalStep(input)) return false;
            }
            std::cerr << "Bellwether continuity walk stopped at " << state.playerX << ',' << state.playerZ
                      << " en route to " << target.x << ',' << target.z << '\n';
            return false;
        };
        const auto waitFor = [&](auto ready, unsigned ticks) {
            for (unsigned tick=0; tick<ticks && !ready(); ++tick)
                if (!arrivalStep(neutral())) return false;
            return ready();
        };
        const auto captureSeatedKit = [&](const char* name) {
            auto input=neutral();
            input.yawRadians=std::atan2(state.chapterCompanion.x-state.playerX,
                                        state.playerZ-state.chapterCompanion.z);
            input.pitchRadians=-.22f;
            return step(input) && render() && capture(name);
        };
        proceed = check(state.chapterCompanion.bellwetherArrival == dialogue::BellwetherArrivalStage::AtLookout &&
            std::all_of(kBellwetherTavernRoute.begin(),kBellwetherTavernRoute.end(),walkTo) &&
            walkTo({playerMark.x,playerMark.z}) && waitFor([&]{return state.tavernConversationAvailable;},120*60) &&
            assessedOnRoad && atHearth() && captureSeatedKit("route-bellwether-tavern.png"),
            "the earned lookout leads through Kit's ankle assessment and the south door to the staffed hearth");
        campaign::storage::StoredCheckpoint tavern;
        if (proceed) {
            auto input = neutral();
            input.commands.interact = state.lastConsumedInteractSequence + 1;
            proceed = check(arrivalStep(input) && waitFor([&]{
                return state.chapterDialogue.tavernConversationLinesResolved == dialogue::kTavernConversation.size() &&
                    state.chapterDialogue.line == dialogue::Line::None;
            },1800), "one ordinary Talk interaction completes the three-line exchange");
        }
        if (proceed) {
            proceed = check(until([&]{
                return campaign::storage::Read(gCampaignValidationDirectory,"slot-2-auto.hrd",tavern).status ==
                    campaign::storage::Status::Read && tavern.checkpoint.id == campaign::CheckpointId::BellwetherTavern &&
                    tavern.checkpoint.dialogue.tavernConversationLinesResolved == dialogue::kTavernConversation.size() &&
                    ctx.campaign->State().outcome == campaign::PlayOutcome::Succeeded;
            },false) && sameHealth(tavern.checkpoint) && tavern.checkpoint.firstAscentCompleted &&
                campaign::CompletedForestProgress(tavern.checkpoint.dialogue),
                "the earned tavern autosave preserves health and completed forest story in the same slot");
        }
        if (proceed) {
            const auto generation = state.worldRoute.generation;
            ShowPauseMenu(ctx,true);
            const bool resumed = click(kCampaignLoadButtonId) && until(catalogue,false) &&
                click(CampaignMenu::FirstChoiceId+1) && until(loadComplete,true) && playing() &&
                state.worldRoute.generation > generation && ctx.campaign->State().activeSlot == 1;
            // The resumed simulation publishes its live interaction candidates
            // on the first ordinary fixed tick after the presentation barrier.
            proceed = check(resumed && step(neutral()) && atHearth() && sameHealth(state.playerVitals) &&
                state.tavernDirectionsAvailable && !state.tavernConversationAvailable &&
                state.chapterDialogue.line == dialogue::Line::None &&
                state.chapterDialogue.tavernConversationLinesResolved == dialogue::kTavernConversation.size() &&
                captureSeatedKit("route-bellwether-reloaded.png"),
                "choosing the same slot resumes the earned Bellwether visit with Talk completed and directions available");
        }
    }
    if(!proceed && !failures)check(false,"bounded route stopped before completing all stages");
    if(turnStartConfigured)check(std::all_of(kitViews.begin(),kitViews.end(),[](bool v){return v;}),
        "actual normal actor captures both departure and first corner joins");
    else if(gRouteNaturalWalkValidation)check(kitViews[2] && kitViews[3],"legacy natural walk records the visible first-corner stages");
    rows.flush();check(bool(rows),"bounded per-frame route receipt written");
    receipt<<"],\"milestones\":{"<<milestones.str()<<"},\"count\":"<<checks<<",\"failures\":"<<failures<<",\"frames\":"<<frames
        <<",\"stagesComplete\":"<<(!failures?"true":"false")<<",\"kitTurnStartOptIn\":"<<(gRouteKitTurnStartValidation?"true":"false")
        <<",\"kitTurnStartConfigured\":"<<(turnStartConfigured?"true":"false")
        <<",\"naturalWalkWithoutScriptedEscortOrSpeechStops\":"<<(gRouteNaturalWalkValidation?"true":"false")
        <<",\"ordinaryLookAtKitPreservingWorldWalk\":"<<(gRouteNaturalWalkValidation?"true":"false")
        <<",\"packagedBellwetherContinuation\":"<<(gBellwetherPackagedPlaytest?"true":"false")
        <<",\"startedFromNewGame\":"<<(gRouteNewGame?"true":"false")
        <<",\"postTombVitality\":"<<journeyHealth.vitality<<",\"postTombHalfHeart\":"<<(journeyHealth.halfHeart?"true":"false")
        <<",\"deathRecoveryTested\":false,\"physicalPlayTested\":false,\"audioListened\":false";
    return failures?1:0;
}

int FinishHiddenRouteValidation(HWND owner,int result)
{
    campaign::storage::StoredCheckpoint source;std::string manifest;
    const bool preserved=HiddenRouteFilesAllowed(gCampaignValidationDirectory,true) &&
        ReadHiddenLookoutManifest(gCampaignValidationDirectory/"manifest.json",manifest) && manifest==gHiddenLookout.manifest &&
        (gRouteNewGame || (campaign::storage::Read(gCampaignValidationDirectory,"slot-1-manual.hrd",source).status==
            campaign::storage::Status::Read && source.encoded==gHiddenLookout.source.encoded));
    if(!preserved || !ObserveHiddenLookoutForeground(owner,"route-owner-destroyed") || gHiddenLookout.receipt.str().empty())result=1;
    auto& receipt=gHiddenLookout.receipt;
    if(receipt.str().empty())receipt<<"{\"schema\":1,\"stagesComplete\":false";
    receipt<<",\"seedAndManifestUnchanged\":"<<(preserved?"true":"false")<<",\"foregroundSamples\":["<<gHiddenLookout.foreground.str()
        <<"],\"foregroundSampleCount\":"<<gHiddenLookout.foregroundSamples<<",\"ownerObservedForeground\":"<<(gHiddenLookout.ownerObserved?"true":"false")
        <<",\"ownerShown\":"<<(gHiddenLookout.ownerShown?"true":"false")<<",\"complete\":"<<(result==0?"true":"false")<<"}\n";
    return WriteReportFile(gCampaignValidationDirectory/"windows-route-validation.json",receipt.str())?result:1;
}
