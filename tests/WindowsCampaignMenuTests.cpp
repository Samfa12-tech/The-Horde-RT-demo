#include "platform/windows/WindowsCampaignMenu.h"
#include "platform/windows/WindowsRendererLaunch.h"
#include <iostream>
#include "platform/windows/WindowsSaveDate.h"
#include <vector>

namespace cp=horde::gameplay::campaign;
using Menu=horde::platform::windows::WindowsCampaignMenu;
namespace {
int checks=0,failures=0;
WNDPROC originalChoiceProcedure=nullptr;
unsigned choiceTextChanges=0,choiceEnableChanges=0;
LRESULT CALLBACK CountChoiceChanges(HWND window,UINT message,WPARAM w,LPARAM l) {
    if(message==WM_SETTEXT)++choiceTextChanges;
    if(message==WM_ENABLE)++choiceEnableChanges;
    return CallWindowProcA(originalChoiceProcedure,window,message,w,l);
}
void Check(bool value,const char* message){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<message<<'\n';}}
LRESULT CALLBACK ParentProc(HWND window,UINT message,WPARAM w,LPARAM l) {
    auto menu=reinterpret_cast<Menu*>(GetWindowLongPtrA(window,GWLP_USERDATA));
    if(message==WM_COMMAND && menu && menu->HandleCommand(LOWORD(w)))return 0;
    return DefWindowProcA(window,message,w,l);
}
void Click(HWND parent,int id){SendMessageA(parent,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(GetDlgItem(parent,id)));}
std::string Text(HWND parent,int id){char text[1024]{};GetWindowTextA(GetDlgItem(parent,id),text,sizeof(text));return text;}
bool Enabled(HWND parent,int id){return IsWindowEnabled(GetDlgItem(parent,id))!=FALSE;}
bool Shown(HWND parent,int id){return (GetWindowLongPtrA(GetDlgItem(parent,id),GWL_STYLE)&WS_VISIBLE)!=0;}

void CheckRendererLaunchMenu()
{
    namespace launch=horde::platform::windows::renderer_launch;
    using Mode=launch::Mode;
    using Backend=horde::vulkan::RtExecutionBackend;
    launch::Support support{.backend=Backend::RayTracingPipeline,.nvidia=true,.temporal=true,
        .dlssSr=true,.dlssRr=false,.fsr=true,.pathTracing=true};
    const auto popup=launch::CreatePopup(support,Mode::FsrBalanced);
    Check(popup!=nullptr,"native next-launch picker has a real menu handle");
    if(popup) {
        const auto state=[&](Mode mode){return GetMenuState(popup,2+static_cast<UINT>(mode),MF_BYCOMMAND);};
        Check((state(Mode::FsrBalanced)&MF_CHECKED) && !(state(Mode::FsrBalanced)&MF_GRAYED) &&
              !(state(Mode::DlssSr)&MF_GRAYED) && (state(Mode::DlssRr)&MF_GRAYED) &&
              (state(Mode::PathTracingRr)&MF_GRAYED),"menu checks the queued renderer and disables missing private runtimes");
        DestroyMenu(popup);
    }
    support.backend=Backend::RayQueryCompute;
    support.nvidia=false;
    support.dlssRr=true;
    Check(!launch::Available(launch::kChoices[static_cast<unsigned>(Mode::PathTracing)],support) &&
          !launch::Available(launch::kChoices[static_cast<unsigned>(Mode::DlssRr)],support) &&
          launch::Available(launch::kChoices[static_cast<unsigned>(Mode::FsrQuality)],support),
          "path tracing needs Pipeline, DLSS needs RTX, and FSR remains provider-admitted");
    wchar_t temp[MAX_PATH]{}, path[MAX_PATH]{};
    const auto length=GetTempPathW(MAX_PATH,temp);
    const bool created=length>0 && length<MAX_PATH && GetTempFileNameW(temp,L"hrt",0,path)!=0;
    Check(created,"next-launch settings test owns a separate INI file");
    if(!created)return;
    Check(WritePrivateProfileStringW(L"audio",L"voiceVolume",L"89",path) &&
          launch::Save(path,Mode::PathTracingRr) && launch::Read(path)==Mode::PathTracingRr &&
          launch::Read(path,true)==Mode::PathTracingRr && !launch::Read(path,true) &&
          GetPrivateProfileIntW(L"audio",L"voiceVolume",0,path)==89,
          "one-shot consumption preserves ordinary INI keys and cannot run on the following launch");
    Check(launch::Save(path,Mode::Temporal) && launch::Save(path,std::nullopt) && !launch::Read(path),
          "clearing the pending renderer leaves no choice to apply");
    DeleteFileW(path);
}

cp::CatalogueEntry Record(int hearts=2,bool upper=false) {
    cp::Checkpoint c;c.vitality=hearts;
    if(upper){c.id=cp::CheckpointId::SafeExit;c.zone=horde::gameplay::simulation::WorldZoneId::TombExterior;
        c.position=horde::gameplay::traversal::kExteriorLanding;c.firstAscentCompleted=true;}
    return {cp::CatalogueStatus::Valid,c,{}};
}
}
int main() {
    // UI/CPU evidence only: never show/activate an owner window, touch desktop
    // input, poll devices, play audio, access save paths or claim RT presentation.
    CheckRendererLaunchMenu();
    WNDCLASSA klass{};klass.lpfnWndProc=ParentProc;klass.hInstance=GetModuleHandleA(nullptr);
    klass.lpszClassName="HordeHiddenCampaignMenuTest";
    if(!RegisterClassA(&klass))return 1;
    const auto foreground=GetForegroundWindow();
    HWND parent=CreateWindowExA(0,klass.lpszClassName,"hidden campaign fixture",WS_OVERLAPPEDWINDOW,
        0,0,800,700,nullptr,nullptr,klass.hInstance,nullptr);
    if(!parent)return 1;
    DYNAMIC_TIME_ZONE_INFORMATION utc{};wcscpy_s(utc.TimeZoneKeyName,L"UTC");
    const auto date=horde::platform::windows::WindowsSaveDate(1767225600,&utc,L"en-US");
    Check(date.find("2026")!=std::string::npos && date.find("12:00:00")!=std::string::npos,"saved instant formatted in injected timezone/locale");
    Check(horde::platform::windows::WindowsSaveDate(0)=="Date unavailable","missing date stays honest");
    std::vector<Menu::Command> commands;
    {
        Menu menu([&](Menu::Command command){commands.push_back(command);});
        SetWindowLongPtrA(parent,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&menu));
        Check(menu.Create(parent),"actual child controls created");
        RECT bounds{0,0,760,660};menu.Layout(bounds);
        Menu::View view;view.phase=Menu::Phase::Ready;view.state.hasLatestCheckpoint=true;
        for(auto& entry:view.catalogue)entry.status=cp::CatalogueStatus::Empty;
        view.catalogue[0]=Record();view.catalogue[1].status=cp::CatalogueStatus::Checking;
        view.catalogue[2].status=cp::CatalogueStatus::Invalid;
        view.catalogue[3].status=cp::CatalogueStatus::ReadError;
        view.catalogue[5]=Record(1,true);
        menu.Refresh(view);menu.Open(Menu::Page::Load,Menu::Origin::Entry);menu.Layout(bounds);
        const auto choice=GetDlgItem(parent,4110);
        originalChoiceProcedure=reinterpret_cast<WNDPROC>(SetWindowLongPtrA(choice,GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(CountChoiceChanges)));
        for(unsigned frame=0;frame<120;++frame)menu.Refresh(view);
        Check(choiceTextChanges==0 && choiceEnableChanges==0,
            "stable catalogue polling does not erase/repaint or re-enable identical slot controls");
        SetWindowLongPtrA(choice,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(originalChoiceProcedure));
        Check(!IsWindowVisible(parent) && menu.Visible(),"owner remains hidden while chooser is logically open");
        Check(Text(parent,4110).find("Checking saves")!=std::string::npos && !Enabled(parent,4110),"slot waits for both reads");
        Check(Text(parent,4111).find("Save unavailable")!=std::string::npos && !Enabled(parent,4111),"unreadable records stay preserved");
        Check(Text(parent,4112).find("Safe exit | 1 / 3 hearts")!=std::string::npos && Text(parent,4112).find("Date unavailable")!=std::string::npos,"slot shows selected progress and honest missing date");
        Check(!Shown(parent,4113) && !Shown(parent,4114) && !Shown(parent,4115),"exactly three primary choices; no separate auto rows");
        Click(parent,4113);Check(commands.empty(),"hidden old choice cannot dispatch");
        Click(parent,4112);Check(commands.size()==1 && commands.back().action==Menu::Action::Load && commands.back().slot==2 && commands.back().kind==cp::SaveKind::Autosave,"third slot loads the same selected record it displays");
        Check(menu.ShouldContinueAfterPresentation(),"deliberate slot Load records direct-continue intent, not presentation success");
        menu.HoldLoadedGame();Check(!menu.ShouldContinueAfterPresentation(),"app deactivation revokes automatic continuation");
        auto forest=Record(2,true);
        forest.checkpoint->id=cp::CheckpointId::ForestEndpoint;forest.checkpoint->contentRevision=2;
        forest.checkpoint->zone=horde::gameplay::simulation::WorldZoneId::Lookout;
        const auto endpoint=horde::gameplay::simulation::kWorldRoutePoints.back();
        forest.checkpoint->position={endpoint.x,endpoint.y,endpoint.z};
        auto& story=forest.checkpoint->dialogue;
        story.rescueConsumed=story.reunionStarted=story.proofAccepted=true;
        story.forestNightConsumed=story.forestWaystoneConsumed=story.forestClueConsumed=story.forestVillageConsumed=true;
        view.catalogue[5]=forest;++view.catalogueRevision;menu.Refresh(view);commands.clear();
        Check(Enabled(parent,4112) && Text(parent,4112).find("Forest lookout | 2 / 3 hearts")!=std::string::npos,
            "forest checkpoint is an independently named loadable autosave");
        Click(parent,4112);Check(commands.size()==1 && commands.back().action==Menu::Action::Load &&
            commands.back().slot==2 && commands.back().kind==cp::SaveKind::Autosave,"forest choice retains exact slot and record kind");
        auto tavern=forest;tavern.checkpoint->id=cp::CheckpointId::BellwetherTavern;
        tavern.checkpoint->contentRevision=cp::kBellwetherContentRevision;
        tavern.checkpoint->zone=cp::Destination(tavern.checkpoint->id);
        tavern.checkpoint->position=cp::kBellwetherCheckpointPosition;
        view.catalogue[5]=tavern;++view.catalogueRevision;menu.Refresh(view);
        Check(Enabled(parent,4112) && Text(parent,4112).find("Bellwether tavern | 2 / 3 hearts")!=std::string::npos,
            "the seated milestone appears as a distinct loadable tavern checkpoint");
        commands.clear();menu.Open(Menu::Page::Save,Menu::Origin::Pause);
        view.catalogue[1].status=cp::CatalogueStatus::Empty;++view.catalogueRevision;menu.Refresh(view);
        Check(!Enabled(parent,4111) && Enabled(parent,4112),"manual invalid slot blocked; independent empty manual allowed");
        Click(parent,4110);Check(commands.empty() && Shown(parent,Menu::ConfirmId),"occupied manual requires explicit confirmation");
        Click(parent,Menu::BackId);Check(commands.empty() && !Shown(parent,Menu::ConfirmId),"cancel confirmation performs no save or owner cancel");
        Click(parent,4110);++view.catalogueRevision;menu.Refresh(view);
        Click(parent,Menu::ConfirmId);Check(commands.empty() && !Shown(parent,Menu::ConfirmId),"catalogue revision revokes stale confirmation");
        Click(parent,4110);Click(parent,Menu::ConfirmId);
        Check(commands.size()==1 && commands.back().action==Menu::Action::SaveManual && commands.back().slot==0,
            "confirmed manual action uses actual native command");
        commands.clear();Click(parent,4112);
        Check(commands.empty() && Shown(parent,Menu::ConfirmId),
            "populated slot requires overwrite confirmation even when only auto exists");
        commands.clear();menu.Open(Menu::Page::NewGame,Menu::Origin::Entry);
        Check(!Enabled(parent,4111),"new game blocks corrupt/read-error slot");
        Click(parent,4111);Check(commands.empty() && !Shown(parent,Menu::ConfirmId),"blocked new game cannot dispatch or offer overwrite confirmation");
        Check(Text(parent,4111).find("Choose another slot")!=std::string::npos,"blocked destination explains recovery choice");
        view.catalogue[1].status=cp::CatalogueStatus::Checking;++view.catalogueRevision;menu.Refresh(view);
        Check(!Enabled(parent,4110),"new game waits for both record checks");
        view.catalogue[1].status=cp::CatalogueStatus::Empty;++view.catalogueRevision;menu.Refresh(view);
        Click(parent,4110);Check(commands.empty() && Text(parent,Menu::TitleId)=="NEW GAME" &&
            Shown(parent,Menu::ConfirmId) && Text(parent,Menu::ConfirmId)=="START NEW GAME" &&
            Text(parent,Menu::StatusId).find("New progress is saved")!=std::string::npos,
            "occupied new game explains manual preservation and latest auto replacement");
        Click(parent,Menu::ConfirmId);Check(commands.size()==1 && commands.back().action==Menu::Action::BeginNewGame,
            "new game requires explicit occupied confirmation");
        commands.clear();menu.Open(Menu::Page::Load,Menu::Origin::Death);
        for(auto phase:{Menu::Phase::Saving,Menu::Phase::Reading,Menu::Phase::Preparing,Menu::Phase::Rebase,Menu::Phase::Presenting}) {
            view.phase=phase;menu.Refresh(view);
            Check(!Enabled(parent,4110) && !Enabled(parent,Menu::RefreshId),"pending phase disables record actions");
            Click(parent,4110);Click(parent,Menu::RefreshId);Check(commands.empty(),"pending synthetic clicks cannot bypass disabled controls");
            Click(parent,Menu::BackId);Check(commands.size()==1 && commands.back().action==Menu::Action::Cancel,"pending Back dispatches owner cancellation");commands.clear();
            Check(!menu.ShouldContinueAfterPresentation(),"cancellation never leaves automatic continuation armed");
        }
        view.phase=Menu::Phase::Failed;view.message="Injected write failure";view.writeUncertain=true;
        menu.Refresh(view);menu.Open(Menu::Page::Save,Menu::Origin::Pause);
        Check(Text(parent,Menu::StatusId).find("Could not save")!=std::string::npos &&
            Text(parent,Menu::StatusId).find("Could not confirm")!=std::string::npos && !Enabled(parent,4110),"uncertain failure remains visible and forbids blind write");
        Click(parent,Menu::RefreshId);Check(commands.size()==1 && commands.back().action==Menu::Action::Refresh,"read-only recheck dispatched after failure");
        commands.clear();Click(parent,Menu::BackId);Check(commands.size()==1 && commands.back().action==Menu::Action::Close,"precommit failure permits close");
        commands.clear();view.phase=Menu::Phase::Presenting;view.message.clear();view.writeUncertain=false;
        view.state.operation=cp::PlayOperation::Load;view.state.outcome=cp::PlayOutcome::Succeeded;
        view.canResumeLoaded=false;menu.Refresh(view);menu.Open(Menu::Page::Load,Menu::Origin::Death);
        Click(parent,Menu::ResumeId);Check(commands.empty() && !Shown(parent,Menu::ResumeId),"logical load success cannot resume before owner RT barrier");
        view.phase=Menu::Phase::Succeeded;menu.Refresh(view);Click(parent,Menu::BackId);
        Check(commands.empty() && !Enabled(parent,Menu::BackId),"postcommit result cannot close and silently resume");
        view.canResumeLoaded=true;menu.Refresh(view);Click(parent,Menu::ResumeId);
        Check(commands.size()==1 && commands.back().action==Menu::Action::Resume,"owner-confirmed frame enables explicit Resume only");
        menu.Close();Check(!menu.Visible() && !Shown(parent,4110) && !menu.HandleCommand(4110),"closed menu rejects command dispatch");
        view.phase=Menu::Phase::Ready;view.canResumeLoaded=false;menu.Refresh(view);
        menu.Open(Menu::Page::Save,Menu::Origin::Pause);commands.clear();Click(parent,4112);Click(parent,Menu::ConfirmId);
        Check(commands.size()==1 && commands.back().action==Menu::Action::SaveManual && !Shown(parent,Menu::ResumeId),
            "historical load success cannot disable a later manual save chooser");
        view={};
        view.phase=Menu::Phase::Ready;
        view.catalogue[0]=Record(2);
        view.catalogue[1]=Record(1,true);
        auto& manual=*view.catalogue[0].checkpoint;
        auto& automatic=*view.catalogue[1].checkpoint;
        manual.schema=automatic.schema=4;
        const auto checkContinue=[&](std::uint64_t manualOrder,std::uint64_t autoOrder,
                                     std::uint64_t manualTime,std::uint64_t autoTime,cp::SaveKind expected) {
            manual.writeSequence=manualOrder;automatic.writeSequence=autoOrder;
            manual.savedAtUnixSeconds=manualTime;automatic.savedAtUnixSeconds=autoTime;
            ++view.catalogueRevision;
            menu.Refresh(view);menu.Open(Menu::Page::Load,Menu::Origin::Entry);
            const char* label=expected==cp::SaveKind::Manual ? "Lower chamber | 2 / 3 hearts" : "Safe exit | 1 / 3 hearts";
            Check(Text(parent,Menu::TitleId)=="LOAD GAME" &&
                  Text(parent,Menu::FirstChoiceId).find("Slot 1  |  Continue")!=std::string::npos &&
                  Text(parent,Menu::FirstChoiceId).find(label)!=std::string::npos,
                  "entry Continue shows a load slot with the selected record's location and hearts");
            commands.clear();Click(parent,Menu::FirstChoiceId);
            Check(commands.size()==1 && commands[0].action==Menu::Action::Load &&
                  commands[0].slot==0 && commands[0].kind==expected && !Shown(parent,Menu::ConfirmId),
                  "Continue loads the displayed record without showing New Game confirmation");
        };
        constexpr std::uint64_t now=1767225600;
        checkContinue(1,2,now,now,cp::SaveKind::Autosave);
        checkContinue(3,2,now-3600,now,cp::SaveKind::Manual);
        checkContinue(0,1,now+3600,now,cp::SaveKind::Autosave);
        checkContinue(0,0,now,now,cp::SaveKind::Manual);
        checkContinue(0,0,0,0,cp::SaveKind::Autosave);
        Check(!IsWindowVisible(parent) && GetForegroundWindow()==foreground,"hidden fixture never changes foreground window");
        SetWindowLongPtrA(parent,GWLP_USERDATA,0);
    }
    DestroyWindow(parent);UnregisterClassA(klass.lpszClassName,klass.hInstance);
    std::cout<<checks<<" Windows campaign menu checks, "<<failures<<" failures; hidden HWND UI/CPU only, no RT presentation claim\n";
    return failures?1:0;
}
