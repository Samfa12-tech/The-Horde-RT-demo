#include "gameplay/campaign/CampaignSaveWorker.h"
#include "gameplay/campaign/CampaignSlotSelection.h"
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>

namespace cp=horde::gameplay::campaign;
namespace save=cp::async;
namespace io=cp::storage;
namespace fs=std::filesystem;
namespace {
int checks=0,failures=0;
void Check(bool value,const char* message){++checks;if(!value){++failures;std::cerr<<message<<'\n';}}
struct Directory {
    fs::path path=fs::temp_directory_path()/("horde-worker-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Directory(){if(!fs::create_directory(path))throw std::runtime_error("exclusive test directory failed");std::ofstream(path/"owned.txt")<<"fixture";}
    ~Directory(){std::error_code ec;if(path.filename().string().starts_with("horde-worker-test-") &&
        fs::weakly_canonical(path.parent_path(),ec)==fs::weakly_canonical(fs::temp_directory_path(),ec) && !ec &&
        fs::is_regular_file(path/"owned.txt"))fs::remove_all(path,ec);}
};
template<class F> bool Until(F f){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    do{if(f())return true;std::this_thread::yield();}while(std::chrono::steady_clock::now()<end);return false;}
void Baseline(save::Coordinator& owner,save::Worker& worker){const auto r=owner.BeginRead();
    Check(r && worker.Submit(*r),"real worker accepts read");
    Check(Until([&]{return owner.Poll();}),"real read returns through owner polling");
    const auto token=owner.State().preparedRead;
    Check(token && owner.UseReadAsWriteBaseline(*token),"owner explicitly accepts real file baseline");}
struct Latch:io::FaultInjector {
    std::mutex mutex;std::condition_variable cv;
    io::Operation operation=io::Operation::Read;bool armed=false,entered=false,released=false;
    std::atomic<unsigned> reads=0;
    void Arm(io::Operation op){std::lock_guard lock(mutex);operation=op;armed=true;entered=released=false;}
    bool Fail(io::Operation op,std::size_t) override {
        if(op==io::Operation::Read)++reads;
        std::unique_lock lock(mutex);if(!armed || op!=operation)return false;
        armed=false;entered=true;cv.notify_all();cv.wait(lock,[&]{return released;});return false;
    }
    bool Entered(){std::unique_lock lock(mutex);return cv.wait_for(lock,std::chrono::seconds(5),[&]{return entered;});}
    void Release(){std::lock_guard lock(mutex);released=true;cv.notify_all();}
};
void SubmitWrite(save::Coordinator& owner,save::Worker& worker) {
    const auto request=owner.BeginWrite();
    Check(request && worker.Submit(*request),"real worker accepts a write with an explicit baseline");
}
void Save(const fs::path& directory,cp::SaveKind kind,const cp::Checkpoint& candidate) {
    // Every call uses new owner/worker objects. The order comes from the files.
    save::Worker worker(directory);save::Coordinator owner;
    Check(owner.OpenSession(*cp::SaveTarget(0,kind)) && owner.NoteCheckpoint(candidate),"save candidate admitted");
    Baseline(owner,worker);SubmitWrite(owner,worker);
    Check(Until([&]{return owner.Poll();}) && owner.State().currentCheckpointStored &&
        owner.State().lastResult.status==io::Status::Committed,"normal write publishes even when its gameplay and time match an older record");
}
void ExpectChoice(const fs::path& directory,cp::SaveKind kind,std::uint64_t sequence,std::uint64_t time,int vitality) {
    std::array<cp::CatalogueEntry,6> entries{};
    for(auto target:{1u,2u}) {
        io::StoredCheckpoint saved;
        const auto result=io::Read(directory,cp::SaveBasename(target),saved);
        Check(result.status==io::Status::Read,"read the actual published slot record");
        entries[target-1]={cp::CatalogueStatus::Valid,saved.checkpoint,result};
    }
    const auto chosen=cp::SelectSlotRecord(entries,0);
    Check(chosen==kind,"Continue chooses the expected file when rebuilt from disk");
    if(chosen) {
        const auto& selected=*entries[*chosen==cp::SaveKind::Manual?0:1].checkpoint;
        Check(selected.writeSequence==sequence && selected.savedAtUnixSeconds==time && selected.vitality==vitality,
            "Continue selects the completed write's exact order, unchanged timestamp and gameplay state");
    }
}
void TestSlotOrdering() {
    using enum cp::SaveKind;
    Directory directory;
    cp::Checkpoint manual,automatic;manual.schema=automatic.schema=4;
    manual.vitality=2;manual.savedAtUnixSeconds=200;
    automatic.vitality=1;automatic.savedAtUnixSeconds=150;
    Check(io::Write(directory.path,cp::SaveBasename(1),manual).status==io::Status::Committed &&
          io::Write(directory.path,cp::SaveBasename(2),automatic).status==io::Status::Committed,"seed two unsequenced legacy records");
    ExpectChoice(directory.path,Manual,0,200,2);
    Save(directory.path,Autosave,automatic);ExpectChoice(directory.path,Autosave,1,150,1);
    manual.savedAtUnixSeconds=150;
    Save(directory.path,Manual,manual);ExpectChoice(directory.path,Manual,2,150,2);
    Save(directory.path,Autosave,automatic);ExpectChoice(directory.path,Autosave,3,150,1);
    manual.savedAtUnixSeconds=100;
    Save(directory.path,Manual,manual);ExpectChoice(directory.path,Manual,4,100,2);
    automatic.savedAtUnixSeconds=50;
    Save(directory.path,Autosave,automatic);ExpectChoice(directory.path,Autosave,5,50,1);

    Latch latch;save::Worker first(directory.path,&latch),second(directory.path);save::Coordinator a,b;
    Check(a.OpenSession(1) && a.NoteCheckpoint(manual) && b.OpenSession(2) && b.NoteCheckpoint(automatic),
        "independent writers for the same slot have separate valid requests");
    Baseline(a,first);Baseline(b,second);
    latch.Arm(io::Operation::FlushFile);SubmitWrite(a,first);
    Check(latch.Entered(),"manual writer is still preparing the atomic replacement");
    SubmitWrite(b,second);
    Check(Until([&]{return b.Poll();}) && b.State().lastResult.status==io::Status::Busy &&
          b.State().error==save::Error::StorageFailure,"competing autosave cannot allocate the manual writer's slot order");
    ExpectChoice(directory.path,Autosave,5,50,1);
    latch.Release();
    Check(Until([&]{return a.Poll();}) && a.State().currentCheckpointStored,"prepared manual publishes after the hold");
    ExpectChoice(directory.path,Manual,6,100,2);
    Baseline(b,second);SubmitWrite(b,second);
    Check(Until([&]{return b.Poll();}) && b.State().currentCheckpointStored,"retry succeeds after re-reading the file baseline");
    ExpectChoice(directory.path,Autosave,7,50,1);
}
}
int main(){
    TestSlotOrdering();
    Directory directory;Latch faults;
    {
        save::Worker worker(directory.path,&faults);
        for(unsigned slot=0;slot<3;++slot) for(auto kind:{cp::SaveKind::Manual,cp::SaveKind::Autosave}){
            save::Coordinator owner;const auto target=cp::SaveTarget(slot,kind);
            Check(target && owner.OpenSession(*target),"three slots have separate manual and latest auto identities");
            cp::Checkpoint c;c.vitality=1+slot;Check(owner.NoteCheckpoint(c),"logical checkpoint valid");Baseline(owner,worker);
            const auto write=owner.BeginWrite();Check(write && worker.Submit(*write),"real worker accepts prepared write");
            Check(Until([&]{return owner.Poll();}) && owner.State().currentCheckpointStored,"real disk publication acknowledges matching revision");
            io::StoredCheckpoint found;Check(io::Read(directory.path,cp::SaveBasename(*target),found).status==io::Status::Read &&
                found.checkpoint.vitality==c.vitality && found.checkpoint.writeSequence==(kind==cp::SaveKind::Manual?1:2),
                "real file round trips and each slot has an independent sequence");
            owner.Close();
        }
        Check(!cp::SaveTarget(3,cp::SaveKind::Manual) && !cp::SaveTarget(0,static_cast<cp::SaveKind>(99)) &&
            cp::SaveBasename(0).empty() && cp::SaveBasename(7).empty(),"closed target roster rejects invalid slot/kind");
        Check(Until([&]{return worker.Idle();}),"owned worker drains");
        save::Coordinator owner;owner.OpenSession(1);cp::Checkpoint newer;newer.vitality=3;
        owner.NoteCheckpoint(newer);Baseline(owner,worker);
        faults.Arm(io::Operation::FlushFile);auto write=owner.BeginWrite();Check(write && worker.Submit(*write),"preparation cancellation starts");
        Check(faults.Entered(),"worker blocks during off-gate file preparation");owner.Cancel();faults.Release();
        Check(Until([&]{return worker.Idle();}) && !owner.Poll(),"cancelled preparation cleans up without depositing success");
        io::StoredCheckpoint found;Check(io::Read(directory.path,cp::SaveBasename(1),found).status==io::Status::Read &&
            found.checkpoint.vitality==1 && found.checkpoint.writeSequence==1,"revocation before gate preserves old file and order");
        Baseline(owner,worker);faults.Arm(io::Operation::AfterPublish);write=owner.BeginWrite();
        Check(write && worker.Submit(*write) && faults.Entered(),"worker reaches off-gate postpublication completion");
        owner.Close(); // Must not wait for the blocked cleanup/durability phase.
        Check(io::Read(directory.path,cp::SaveBasename(1),found).status==io::Status::Read && found.checkpoint.vitality==3 &&
              found.checkpoint.writeSequence==3,
            "already-authorized publication is visible and a cancelled attempt consumed no order");
        faults.Release();Check(Until([&]{return worker.Idle();}) && !owner.Poll() && owner.State().phase==save::Phase::Closed,
            "late finalized receipt cannot revive closed owner");
        save::Coordinator a,b,c;a.OpenSession(1);b.OpenSession(2);c.OpenSession(3);
        faults.Arm(io::Operation::Read);const auto ar=a.BeginRead(),br=b.BeginRead(),cr=c.BeginRead();
        Check(ar && worker.Submit(*ar) && faults.Entered(),"one IO request can be active");
        Check(br && worker.Submit(*br) && cr && !worker.Submit(*cr),"one waiting request bounds queue; excess rejected");
        const auto reads=faults.reads.load();a.Close();b.Close();c.Close();faults.Release();worker.Stop();
        Check(faults.reads==reads && !a.Poll() && !b.Poll(),"revocation plus shutdown drops queued work and joins owned thread");
    }
    for(const auto& file:fs::directory_iterator(directory.path))Check(file.path().filename().string().find(".pending-")==std::string::npos,
        "cancelled and completed writes leave no owned pending files");
    std::cout<<checks<<" campaign worker checks, "<<failures<<" failures\n";return failures?1:0;
}
