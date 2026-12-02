#include "gameplay/campaign/CampaignCheckpointCodec.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace cp=horde::gameplay::campaign;
namespace codec=cp::codec;
namespace dlg=horde::gameplay::dialogue;
namespace sim=horde::gameplay::simulation;
namespace tr=horde::gameplay::traversal;
namespace {
int checks=0,failures=0;
void Check(bool result,const char* message) {++checks;if(!result) {++failures;std::cerr<<message<<'\n';}}
std::uint32_t ReferenceCrc(std::span<const std::byte> bytes) {
    std::uint32_t crc=0xffffffffu;
    for(auto b:bytes) {
        crc^=std::to_integer<unsigned>(b);
        for(int bit=0;bit<8;++bit) crc=(crc&1)?(crc>>1)^0xedb88320u:crc>>1;
    }
    return ~crc;
}
void Put(std::vector<std::byte>& bytes,std::size_t offset,std::uint32_t value) {
    for(unsigned i=0;i<4;++i) bytes[offset+i]=std::byte((value>>(8*i))&255u);
}
void Rechecksum(std::vector<std::byte>& bytes) {Put(bytes,16,ReferenceCrc(std::span<const std::byte>(bytes).subspan(20)));}
std::vector<std::byte> FromHex(std::string_view hex) {
    const auto nibble=[](char c)->unsigned{return c<='9'?c-'0':c-'a'+10;};
    std::vector<std::byte> result;
    for(std::size_t i=0;i<hex.size();i+=2) result.push_back(std::byte((nibble(hex[i])<<4)|nibble(hex[i+1])));
    return result;
}
cp::Checkpoint Upper() {
    cp::Checkpoint c;c.id=cp::CheckpointId::SafeExit;c.zone=sim::WorldZoneId::TombExterior;
    c.position=tr::kExteriorLanding;c.firstAscentCompleted=true;
    c.dialogue.grateConsumed=c.dialogue.rescueConsumed=c.dialogue.reunionStarted=true;
    c.dialogue.waitingForRaise=true;return c;
}
cp::Checkpoint Endpoint() {
    auto c=Upper();c.contentRevision=2;c.id=cp::CheckpointId::ForestEndpoint;
    c.zone=sim::WorldZoneId::Lookout;
    const auto p=sim::kWorldRoutePoints.back();c.position={p.x,p.y,p.z};
    c.yaw=2.51f;c.pitch=-.15f;
    c.dialogue.waitingForRaise=false;c.dialogue.proofAccepted=true;
    c.dialogue.forestNightConsumed=c.dialogue.forestWaystoneConsumed=true;
    c.dialogue.forestClueConsumed=c.dialogue.forestVillageConsumed=true;
    return c;
}
std::vector<std::byte> Encode(const cp::Checkpoint& c) {
    std::vector<std::byte> bytes;codec::Error error=codec::Error::Corrupt;
    Check(codec::Encode(c,bytes,error) && error==codec::Error::None,"valid record encodes without residual error");
    return bytes;
}
void Reject(std::span<const std::byte> bytes,codec::Error expected) {
    auto output=Upper();output.schema=3;output.flask={true,3};output.vitality=2;output.yaw=.33f;output.swordStowed=true;
    const auto original=Encode(output);codec::Error error=codec::Error::None;
    const bool decoded=codec::Decode(bytes,output,error);
    if(decoded || error!=expected)
        std::cerr<<"Decode rejection expected "<<static_cast<int>(expected)<<", got "<<static_cast<int>(error)
            <<" for "<<bytes.size()<<" bytes\n";
    Check(!decoded && error==expected,"invalid bytes reject with the expected typed error");
    Check(Encode(output)==original,"decode failure preserves every destination field");
}
void RoundTrip(const cp::Checkpoint& c) {
    constexpr std::array<std::size_t,cp::kKitCompassSchema+1> lengths{0,162,163,168,177,185,186,187,188,189,190,191,192,197,198,199,200,201,202,203,204,205,206};
    const auto bytes=Encode(c);Check(bytes.size()==lengths[c.schema]+(c.writeSequence?8:0) && bytes.size()<=codec::kMaxFileBytes,
        "canonical format has a fixed bounded length");
    Check(bytes==Encode(c),"repeated encoding is deterministic");
    auto output=Upper();output.vitality=2;codec::Error error=codec::Error::Malformed;
    Check(codec::Decode(bytes,output,error) && error==codec::Error::None,"encoded checkpoint decodes successfully");
    Check(Encode(output)==bytes,"every logical field and float bit pattern round trips canonically");
}
}
int main() {
    {
        cp::TreasurePurse purse;
        Check(!purse.HasEarnedCoins() && purse.CanCollectOrdinarySilver() && purse.CollectOrdinarySilver() &&
            !purse.CanCollectOrdinarySilver() && purse.ordinarySilver==cp::OrdinarySilverProgress::Carried,
            "ordinary silver can be collected once and remains carried until sold");
        Check(!purse.HasEarnedCoins() && purse.CanSellOrdinarySilver(),
            "carried silver can be sold but does not count as earned coins");
        Check(purse.SellOrdinarySilver() && purse.coins==cp::TreasurePurse::kOrdinarySilverSaleCoins && purse.HasEarnedCoins() &&
            !purse.CanSellOrdinarySilver() && !purse.CanCollectOrdinarySilver(),
            "selling ordinary silver grants its fixed coins once");
        Check(purse.CanBuyLanternFitting() && purse.BuyLanternFitting() && purse.coins==0 &&
            purse.lanternFittingPurchased && !purse.BuyLanternFitting(),
            "sold silver can buy the shared fitting and spend the exact balance");
        auto boundary=cp::TreasurePurse{};
        boundary.ordinarySilver=cp::OrdinarySilverProgress::Carried;
        boundary.coins=cp::TreasurePurse::kMaximumCoins-cp::TreasurePurse::kOrdinarySilverSaleCoins;
        Check(boundary.CanSellOrdinarySilver() && boundary.SellOrdinarySilver() &&
            boundary.coins==cp::TreasurePurse::kMaximumCoins,
            "silver sale arithmetic permits the exact wallet maximum");
        boundary.ordinarySilver=cp::OrdinarySilverProgress::Carried;
        --boundary.coins;
        const auto before=boundary;
        Check(!boundary.CanSellOrdinarySilver() && !boundary.SellOrdinarySilver() && boundary==before,
            "silver sale arithmetic rejects overflow without changing state");
        cp::TreasurePurse registerReward;
        Check(registerReward.ClaimRegisterReward() && registerReward.HasEarnedCoins() &&
            registerReward.CanBuyLanternFitting(),
            "the existing register reward remains eligible for the same fitting");
    }
    auto tavern=Endpoint();
    tavern.contentRevision=cp::kBellwetherContentRevision;tavern.id=cp::CheckpointId::BellwetherTavern;
    tavern.zone=cp::Destination(tavern.id);
    tavern.position=cp::kBellwetherCheckpointPosition;tavern.yaw=-1.40f;tavern.pitch=-.22f;
    RoundTrip(tavern);
    auto compass=tavern;compass.schema=cp::kKitCompassSchema;compass.kitCompassOwned=true;
    RoundTrip(compass);
    auto droppedCompass=compass;droppedCompass.schema=cp::kMillTallySchema;
    std::vector<std::byte> droppedBytes;codec::Error droppedError=codec::Error::None;
    Check(!codec::Encode(droppedCompass,droppedBytes,droppedError) &&
          droppedError==codec::Error::InvalidCheckpoint,
          "compass ownership cannot be encoded through a pre-compass schema");
    auto legacyTavern=tavern;legacyTavern.schema=cp::kMillTallySchema;
    const auto legacyTavernBytes=Encode(legacyTavern);cp::Checkpoint migratedTavern;
    codec::Error migratedError=codec::Error::Corrupt;
    Check(codec::Decode(legacyTavernBytes,migratedTavern,migratedError) &&
        !migratedTavern.kitCompassOwned && Encode(migratedTavern)==legacyTavernBytes,
        "pre-compass tavern records decode without inventing ownership or rewriting bytes");
    auto deliveredPrivy=tavern;
    deliveredPrivy.schema=cp::kPrivyRagSchema;
    deliveredPrivy.dialogue.hearthLinesResolved=dlg::kHearthLines.size();
    deliveredPrivy.dialogue.tavernConversationLinesResolved=dlg::kTavernConversation.size();
    deliveredPrivy.privyRagDelivered=true;
    RoundTrip(deliveredPrivy);
    auto deliveredBytes=Encode(deliveredPrivy);
    Check(deliveredBytes.size()==203 && deliveredBytes.back()==std::byte{1},
          "schema19 appends one delivered bit after the complete schema18 payload");
    using cp::MillTallyAction;
    using cp::MillTallyProgress;
    auto tally=deliveredPrivy;
    tally.schema=cp::kMillTallySchema;
    const auto apply=[&](MillTallyAction action,MillTallyProgress progress) {
        Check(tally.treasurePurse.ApplyMillTallyAction(action) && tally.treasurePurse.millTally==progress,
              "the tally transition changes ownership exactly once");
        RoundTrip(tally);
        const auto before=tally.treasurePurse;
        Check(!tally.treasurePurse.ApplyMillTallyAction(action) && tally.treasurePurse==before,
              "the same tally input cannot repeat a transition");
    };
    apply(MillTallyAction::Take,MillTallyProgress::Carried);
    auto direct=tally;
    Check(direct.treasurePurse.ApplyMillTallyAction(MillTallyAction::Return) &&
          direct.treasurePurse.millTally==MillTallyProgress::Returned &&
          direct.treasurePurse.coins==0 && !direct.treasurePurse.HasEarnedCoins(),
          "the stamp can be returned directly without sale or a reward");
    RoundTrip(direct);
    apply(MillTallyAction::Sell,MillTallyProgress::Sold);
    Check(tally.treasurePurse.coins==cp::TreasurePurse::kMillTallySaleCoins &&
          !tally.treasurePurse.ApplyMillTallyAction(MillTallyAction::Return) &&
          !tally.treasurePurse.ApplyMillTallyAction(MillTallyAction::Recover),
          "the sale credits exactly the quote and retains the stamp at the dealer until claimed");
    Check(tally.treasurePurse.BuyLanternFitting() && tally.treasurePurse.coins==0,
          "buying the ordinary fitting can spend every coin from the tally sale");
    apply(MillTallyAction::RecordClaim,MillTallyProgress::ClaimRecorded);
    apply(MillTallyAction::Recover,MillTallyProgress::Recovered);
    Check(!tally.treasurePurse.ApplyMillTallyAction(MillTallyAction::Sell),
          "recovered items cannot earn the sale again");
    apply(MillTallyAction::Return,MillTallyProgress::ReturnedAfterSale);
    Check(tally.treasurePurse.coins==0 && tally.treasurePurse.lanternFittingPurchased,
          "recovering and returning never reverses the spent unrelated purchase");
    auto invalidTally=Encode(tally);
    invalidTally.back()=std::byte{7};Rechecksum(invalidTally);
    Reject(invalidTally,codec::Error::InvalidCheckpoint);
    auto legacyTally=tally;legacyTally.schema=cp::kBellwetherAnkleSchema;
    Check(!cp::Validate(legacyTally),"legacy layouts cannot silently drop named ownership");
    auto inflated=tally;
    inflated.treasurePurse.coins=cp::TreasurePurse::kMillTallySaleCoins+1u;
    Check(!cp::Validate(inflated),"the named sale cannot create more coins than its quote");
    cp::Checkpoint legacyReader;
    codec::Error tallyError{};
    Check(codec::Decode(deliveredBytes,legacyReader,tallyError) &&
          legacyReader.treasurePurse.millTally==MillTallyProgress::Unfound &&
          Encode(legacyReader)==deliveredBytes,
          "existing tavern saves open with the stamp unfound and preserve their bytes");

    auto availablePrivy=deliveredPrivy;availablePrivy.privyRagDelivered=false;
    const auto availableBytes=Encode(availablePrivy);
    Check(availableBytes.back()==std::byte{0},"schema19 encodes Available with a canonical false byte");
    auto badDeliveredBool=deliveredBytes;badDeliveredBool.back()=std::byte{2};Rechecksum(badDeliveredBool);
    Reject(badDeliveredBool,codec::Error::Malformed);
    auto unearnedPrivy=deliveredPrivy;unearnedPrivy.dialogue.tavernConversationLinesResolved--;
    Check(!cp::Validate(unearnedPrivy),"the delivered fact requires completed Bellwether Talk");
    unearnedPrivy=deliveredPrivy;unearnedPrivy.schema=cp::kOrdinarySilverSchema;
    Check(!cp::Validate(unearnedPrivy),"schema18 cannot carry a delivered privy fact");
    unearnedPrivy=deliveredPrivy;unearnedPrivy.contentRevision=cp::kForestContentRevision;
    Check(!cp::Validate(unearnedPrivy),"the delivered fact requires Bellwether content revision");
    auto assessed=Endpoint();
    assessed.schema=cp::kBellwetherAnkleSchema;
    assessed.bellwetherAnkleAssessed=true;
    RoundTrip(assessed);
    auto badAnkle=Encode(assessed);
    Check(badAnkle.size()==204 && badAnkle.back()==std::byte{1},"schema20 appends the roadside fact");
    badAnkle.back()=std::byte{2};Rechecksum(badAnkle);
    Reject(badAnkle,codec::Error::Malformed);
    auto unearnedAnkle=assessed;unearnedAnkle.dialogue.forestVillageConsumed=false;
    Check(!cp::Validate(unearnedAnkle),"the roadside fact requires the completed lookout story");
    unearnedAnkle=assessed;unearnedAnkle.schema=cp::kPrivyRagSchema;
    Check(!cp::Validate(unearnedAnkle),"schema19 cannot silently drop the roadside fact");
    auto oldLookout=Endpoint();oldLookout.schema=cp::kPrivyRagSchema;
    const auto oldBytes=Encode(oldLookout);
    codec::Error oldError{};
    Check(codec::Decode(oldBytes,assessed,oldError) && !assessed.bellwetherAnkleAssessed &&
          Encode(assessed)==oldBytes,"earlier lookout saves still begin before the assessment");
    for(unsigned line=1;line<=3;++line) {
        auto spoken=tavern;spoken.dialogue.hearthLinesResolved=line;
        Check(!cp::Validate(spoken),"old schema cannot silently drop hearth progress");
        spoken.schema=cp::kHearthSpeechSchema;RoundTrip(spoken);
        auto bad=Encode(spoken);bad.back()=std::byte{4};Rechecksum(bad);
        Reject(bad,codec::Error::InvalidCheckpoint);
        spoken.dialogue.activeLine=dlg::Line::TavernWork;
        Check(!cp::Validate(spoken),"an active local caption cannot become saved playback");
    }
    for(unsigned line=1;line<=3;++line) {
        auto exchange=tavern;
        exchange.schema=cp::kHearthSpeechSchema;
        exchange.dialogue.hearthLinesResolved=3;
        exchange.dialogue.tavernConversationLinesResolved=line;
        Check(!cp::Validate(exchange),"old schemas cannot silently drop conversation progress");
        exchange.schema=cp::kTavernConversationSchema;
        RoundTrip(exchange);
        auto bad=Encode(exchange);bad.back()=std::byte{4};Rechecksum(bad);
        Reject(bad,codec::Error::InvalidCheckpoint);
        exchange.dialogue.hearthLinesResolved=2;
        Check(!cp::Validate(exchange),"the tavern conversation follows the settled hearth sequence");
    }
    auto wrongChair=tavern;wrongChair.position.y+=.05f;
    Check(!cp::Validate(wrongChair),"the tavern record pins the real safe floor height");
    auto earlyTavern=tavern;earlyTavern.dialogue.forestVillageConsumed=false;
    Check(!cp::Validate(earlyTavern),"the tavern record requires completed lookout progress");
    auto revisit=tavern;revisit.id=cp::CheckpointId::SafeExit;revisit.zone=sim::WorldZoneId::TombExterior;
    revisit.position=tr::kExteriorLanding;
    RoundTrip(revisit);
    {
        using horde::gameplay::bellwether::MillPreparation;
        auto mill=tavern;
        mill.schema=cp::kTavernConversationSchema;
        mill.dialogue.hearthLinesResolved=dlg::kHearthLines.size();
        mill.dialogue.tavernConversationLinesResolved=dlg::kTavernConversation.size();
        cp::Checkpoint decoded;
        codec::Error error{};
        Check(codec::Decode(Encode(mill),decoded,error) && decoded.millPreparation==MillPreparation::Unexamined,
            "a completed tavern save from before the mill can start mill preparation");
        for(auto progress:{MillPreparation::BearingNeeded,MillPreparation::BearingRecovered,MillPreparation::FitChecked,
                           MillPreparation::RigTrialReady,MillPreparation::RigTested,
                           MillPreparation::BearingSeated,MillPreparation::GearingVerified}) {
            mill.millPreparation=progress;
            mill.schema=cp::kTavernConversationSchema;
            Check(!cp::Validate(mill),"an older schema never silently discards mill preparation");
            mill.schema=cp::kMillPreparationSchema;
            RoundTrip(mill);
        }
        auto corrupt=Encode(mill);corrupt.back()=std::byte{8};Rechecksum(corrupt);
        Reject(corrupt,codec::Error::InvalidCheckpoint);
        --mill.dialogue.tavernConversationLinesResolved;
        Check(!cp::Validate(mill),"mill preparation requires the earned tavern conversation");
    }
    {
        auto salvager=tavern;
        salvager.schema=cp::kSalvagerShorePracticeSchema;
        salvager.dialogue.hearthLinesResolved=dlg::kHearthLines.size();
        salvager.dialogue.tavernConversationLinesResolved=dlg::kTavernConversation.size();
        salvager.salvagerShorePracticeCompleted=true;
        RoundTrip(salvager);

        auto old=salvager;
        old.schema=cp::kMillPreparationSchema;
        old.salvagerShorePracticeCompleted=false;
        const auto oldBytes=Encode(old);
        auto fallback=salvager;
        codec::Error error{};
        Check(codec::Decode(oldBytes,fallback,error) && error==codec::Error::None &&
              !fallback.salvagerShorePracticeCompleted && Encode(fallback)==oldBytes,
              "old schema records default the absent salvager shore practice flag");

        auto malformed=Encode(salvager);
        malformed.back()=std::byte{2};
        Rechecksum(malformed);
        Reject(malformed,codec::Error::Malformed);

        auto truncated=Encode(salvager);
        truncated.pop_back();
        Put(truncated,12,180);
        Rechecksum(truncated);
        Reject(truncated,codec::Error::Malformed);
    }
    // Schema5 is used only when a safe exterior save must retain bypassed
    // guards. Their health and defeated bits are independent authoritative data.
    for(int a:{0,1,2})for(int b:{0,1,2}) {
        auto c=Upper();c.schema=5;c.guardHealth={a,b};
        c.defeatedGuards=(a==0?1u:0u)|(b==0?2u:0u);
        c.flaskRecorded=true;c.flask={false,1};c.savedAtUnixSeconds=1793314800;
        RoundTrip(c);
        const auto bytes=Encode(c);
        for(std::size_t offset:{177u,181u}) {
            auto bad=bytes;Put(bad,offset,3);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
            bad=bytes;Put(bad,offset,0xffffffffu);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        }
        auto conflict=bytes;Put(conflict,60,c.defeatedGuards^1u);Rechecksum(conflict);
        Reject(conflict,codec::Error::InvalidCheckpoint);
        for(std::size_t length:{177u,181u,184u}) {
            auto shortBytes=bytes;shortBytes.resize(length);Put(shortBytes,12,static_cast<std::uint32_t>(length-20));
            Rechecksum(shortBytes);Reject(shortBytes,codec::Error::Malformed);
        }
        if(c.defeatedGuards!=3) {
            auto lower=c;lower.id=cp::CheckpointId::LowerClaimed;lower.zone=sim::WorldZoneId::Dungeon;
            lower.position=tr::kLowerLanding;lower.firstAscentCompleted=false;lower.dialogue={};
            Check(!cp::Validate(lower),"live tomb guards cannot produce a lower-room recovery point");
        }
        auto legacy=c;legacy.schema=4;
        Check(c.defeatedGuards==3 ? cp::Validate(legacy):!cp::Validate(legacy),
              "legacy schema4 cannot silently gain surviving-guard semantics");
    }

    for(auto seconds:{0ULL,1793314800ULL,253402300799ULL}) {
        auto dated=Upper();dated.schema=4;dated.flaskRecorded=true;dated.savedAtUnixSeconds=seconds;dated.halfHeart=true;dated.flask={true,2};RoundTrip(dated);
    }
    {auto bad=Upper();bad.schema=4;bad.savedAtUnixSeconds=253402300800ULL;
     std::vector<std::byte> out;codec::Error error{};Check(!codec::Encode(bad,out,error),"out-of-range timestamp rejected without writing");}
    static_assert(codec::kMaxFileBytes<=4096);
    // Independent literal format fixture pins magic, field order, LE floats,
    // zero-filled continuations, payload length and IEEE CRC32 0x01703382.
    const auto golden=FromHex(
        "48524443504b5400010000008e00000082337001010000000100000001000000"
        "00000000cdcc06c2333373bf333373c1db0fc9bf000000000300000003000000"
        "01010101010000006666e6bf333373c1db0fc9bf0ad7a3bd000080c0333373c1"
        "00000000000080c0333373c10000000000000000000000000000000000000000"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "0000");
    const auto baseline=Encode(cp::Checkpoint{});
    Check(baseline==golden && golden.size()==162,"default checkpoint exactly matches golden bytes and checksum");
    Check(ReferenceCrc(std::span<const std::byte>(golden).subspan(20))==0x01703382u,"golden payload checksum is fixed independently");
    RoundTrip(cp::Checkpoint{});
    // Literal pre-flask schema2 pins the half-heart byte/CRC independently.
    const auto goldenHalf=FromHex(
        "48524443504b5400010000008f00000000eac598020000000100000001000000"
        "00000000cdcc06c2333373bf333373c1db0fc9bf000000000100000003000000"
        "01010101010000006666e6bf333373c1db0fc9bf0ad7a3bd000080c0333373c1"
        "00000000000080c0333373c10000000000000000000000000000000000000000"
        "0000000000000000000000000000000000000000000000000000000000000000"
        "000001");
    auto pinnedHalf=cp::Checkpoint{};pinnedHalf.schema=2;pinnedHalf.vitality=1;pinnedHalf.halfHeart=true;
    Check(Encode(pinnedHalf)==goldenHalf && goldenHalf.size()==163,
        "existing schema2 half-heart record keeps its exact golden bytes");
    for(const auto& oldBytes:{golden,goldenHalf}) {
        auto loaded=Endpoint();loaded.schema=3;loaded.flask={true,3};codec::Error error{};
        Check(codec::Decode(oldBytes,loaded,error) && loaded.flask==horde::gameplay::healing::FlaskResources{false,0} &&
              loaded.flask.Capacity()==2 && Encode(loaded)==oldBytes,
              "old schema1/2 decode empty base resources without rewriting health/progress bytes");
    }
    for(int health:{1,2,3}) for(bool half:{false,true}) for(bool upgraded:{false,true})
        for(unsigned charges=0;charges<=(upgraded?3u:2u);++charges)
            for(auto c:{cp::Checkpoint{},Upper(),Endpoint()}) {
                c.schema=3;c.vitality=health;c.halfHeart=half;c.flask={upgraded,charges};RoundTrip(c);
                const auto bytes=Encode(c);cp::Checkpoint loaded;codec::Error error{};
                Check(codec::Decode(bytes,loaded,error) && loaded.schema==3 &&
                      loaded.vitality==health && loaded.halfHeart==half && loaded.flask==c.flask,
                      "schema3 independently preserves exact resources and half health at every boundary");
            }
    {
        auto c=Endpoint();c.schema=3;c.vitality=1;c.halfHeart=true;c.flask={true,3};
        const auto bytes=Encode(c);
        // The historical142-byte prefix is followed by halfHeart, upgraded,
        // then a canonical LE32 charge count. No padding/timer is admitted.
        Check(bytes.size()==168 && bytes[162]==std::byte{1} && bytes[163]==std::byte{1} &&
              bytes[164]==std::byte{3} && bytes[165]==std::byte{0} &&
              bytes[166]==std::byte{0} && bytes[167]==std::byte{0},
              "schema3 extension has exact documented byte order and size");
        for(std::size_t offset:{162u,163u}) {
            auto bad=bytes;bad[offset]=std::byte{2};Rechecksum(bad);Reject(bad,codec::Error::Malformed);
        }
        for(auto invalidCount:{4u,0xffffffffu}) {
            auto bad=bytes;Put(bad,164,invalidCount);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        }
        auto base=bytes;base[163]=std::byte{0};Rechecksum(base);Reject(base,codec::Error::InvalidCheckpoint);
        for(std::uint32_t schema:{1u,2u}) {
            auto bad=bytes;Put(bad,20,schema);Rechecksum(bad);Reject(bad,codec::Error::Malformed);
        }
        auto future=bytes;Put(future,20,cp::kKitCompassSchema+1);Rechecksum(future);Reject(future,codec::Error::UnsupportedSchema);
        for(std::uint32_t shortLength:{142u,143u,147u}) {
            auto bad=bytes;bad.resize(20+shortLength);Put(bad,12,shortLength);Rechecksum(bad);
            Reject(bad,codec::Error::Malformed);
        }
        auto extra=bytes;extra.push_back(std::byte{0});Put(extra,12,149);Rechecksum(extra);
        Reject(extra,codec::Error::Malformed);
        for(std::size_t length=0;length<bytes.size();++length)
            Reject(std::span<const std::byte>(bytes).first(length),codec::Error::Malformed);
    }
    for(std::uint32_t schema:{1u,2u}) for(bool upgraded:{false,true}) {
        auto invalid=cp::Checkpoint{};invalid.schema=schema;invalid.flask={upgraded,1};
        codec::Error error{};std::vector<std::byte> untouched{std::byte{66}};
        Check(!codec::Encode(invalid,untouched,error) && error==codec::Error::InvalidCheckpoint &&
              untouched==std::vector<std::byte>{std::byte{66}},
              "legacy encode cannot silently discard nonempty or upgraded resources");
    }

    for(int health:{1,2,3}) for(bool half:{false,true}) {
        for(auto c:{cp::Checkpoint{},Upper(),Endpoint()}) {
            c.schema=2;c.vitality=health;c.halfHeart=half;RoundTrip(c);
            const auto bytes=Encode(c);codec::Error error{};cp::Checkpoint loaded;
            Check(codec::Decode(bytes,loaded,error) && loaded.schema==2 &&
                  loaded.vitality==health && loaded.halfHeart==half,
                  "schema2 preserves every half-heart health and boundary exactly");
        }
    }
    {
        auto c=cp::Checkpoint{};c.schema=2;c.vitality=1;c.halfHeart=true;
        auto bytes=Encode(c);bytes.back()=std::byte{2};Rechecksum(bytes);
        Reject(bytes,codec::Error::Malformed);
        bytes=Encode(c);bytes.pop_back();Put(bytes,12,142);Rechecksum(bytes);
        Reject(bytes,codec::Error::Malformed);
        bytes=baseline;bytes.push_back(std::byte{0});Put(bytes,12,143);Rechecksum(bytes);
        Reject(bytes,codec::Error::Malformed);
        auto legacy=cp::Checkpoint{};legacy.halfHeart=true;codec::Error error{};
        std::vector<std::byte> sentinel{std::byte{55}};
        Check(!codec::Encode(legacy,sentinel,error) && error==codec::Error::InvalidCheckpoint &&
              sentinel==std::vector<std::byte>{std::byte{55}},
              "schema1 cannot silently discard half health and failure preserves output");
        cp::Checkpoint old;old.schema=2;old.halfHeart=true;
        Check(codec::Decode(golden,old,error) && !old.halfHeart && old.schema==1 &&
              Encode(old)==golden,"legacy decode clears stale fractions and keeps original bytes");
    }

    // The new logical content uses the same envelope/payload; historical lower
    // and summit bytes retain revision 1 and require no rewrite or migration.
    Check(cp::Checkpoint{}.contentRevision==1 && Upper().contentRevision==1,
        "old boundary content revisions remain unchanged");
    for(int health:{1,2,3}) for(bool sword:{false,true}) for(bool high:{false,true}) {
        auto endpoint=Endpoint();endpoint.vitality=health;
        endpoint.swordStowed=sword;endpoint.lanternHigh=high;RoundTrip(endpoint);
        auto returned=endpoint;returned.id=cp::CheckpointId::LowerClaimed;
        returned.zone=sim::WorldZoneId::Dungeon;returned.position=tr::kLowerLanding;
        returned.yaw=-1.57079632679f;returned.pitch=0;RoundTrip(returned);
        returned.id=cp::CheckpointId::SafeExit;returned.zone=sim::WorldZoneId::TombExterior;
        returned.position=tr::kExteriorLanding;returned.yaw=0;RoundTrip(returned);
    }
    {
        const auto encoded=Encode(Endpoint());
        Check(encoded.size()==golden.size() && encoded[8]==std::byte{1} && encoded[12]==std::byte{142},
            "forest content keeps format 1 and the exact bounded payload length");
        auto historical=Upper();codec::Error error{};
        Check(codec::Decode(golden,historical,error) && Encode(historical)==golden,
            "revision-1 golden still decodes and re-encodes byte-for-byte after endpoint support");
    }
    for(bool upper:{false,true}) for(int health:{1,2,3}) for(bool sword:{false,true}) for(bool high:{false,true}) {
        auto c=upper?Upper():cp::Checkpoint{};c.vitality=health;c.swordStowed=sword;c.lanternHigh=high;
        c.yaw=.43f;c.pitch=-.12f;c.torchDropX=-2.2f;c.torchDropZ=-15.4f;
        c.torchDropYaw=.8f;c.torchDropPitch=.1f;
        c.guards={cp::GuardPose{-4.2f,-15.1f,.2f},cp::GuardPose{-6.2f,-16.4f,-1.1f}};
        RoundTrip(c);
    }
    {
        auto c=cp::Checkpoint{};c.dialogue.rescueConsumed=true;c.dialogue.activeLine=dlg::Line::RescueFound;
        c.dialogue.continuations[0]=dlg::Line::RescueRope;c.dialogue.continuationCount=1;RoundTrip(c);
        c=Upper();c.dialogue.activeLine=dlg::Line::ReunionQuestion;RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::ReunionHint;c.dialogue.reminderConsumed=true;RoundTrip(c);
        c=Upper();c.dialogue.waitingForRaise=false;c.dialogue.proofAccepted=true;
        c.dialogue.activeLine=dlg::Line::ReunionProof;c.dialogue.continuationCount=2;
        c.dialogue.continuations[0]=dlg::Line::ReunionFirstPiece;c.dialogue.continuations[1]=dlg::Line::ReunionDepart;RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::None;c.dialogue.continuationCount=0;c.dialogue.continuations={};RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::ReunionDepart;
        c.dialogue.continuationCount=1;c.dialogue.continuations[0]=dlg::Line::FlaskEmpty;RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::FlaskTopup;
        c.dialogue.continuationCount=0;c.dialogue.continuations={};RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::ForestNight;c.dialogue.forestNightConsumed=true;
        c.dialogue.continuationCount=2;c.dialogue.continuations[0]=dlg::Line::ForestWaystone;
        c.dialogue.continuations[1]=dlg::Line::ForestClue;RoundTrip(c);
        c.dialogue.activeLine=dlg::Line::ForestVillage;c.dialogue.continuationCount=0;c.dialogue.continuations={};
        c.dialogue.forestWaystoneConsumed=c.dialogue.forestClueConsumed=c.dialogue.forestVillageConsumed=true;RoundTrip(c);
        c=cp::Checkpoint{};c.dialogue.activeLine=dlg::Line::Grate;RoundTrip(c);
        c=cp::Checkpoint{};c.yaw=-0.0f;c.pitch=-0.0f;c.guards[0].yaw=-0.0f;RoundTrip(c);
        // Live guttering tracks a moving player beyond the trigger rectangle.
        c=cp::Checkpoint{};c.torchDropX=-3.1f;c.torchDropZ=-15.2f;RoundTrip(c);
        c=Upper();c.torchDropX=-3.1f;c.torchDropZ=-15.2f;RoundTrip(c);
        c=cp::Checkpoint{};c.torchDropX=-2.48f;c.torchDropZ=-16.4f;RoundTrip(c); // original schema-1 edge anchor
    }
    // Every possible truncation boundary fails without modifying output.
    for(std::size_t length=0;length<baseline.size();++length)
        Reject(std::span<const std::byte>(baseline).first(length),codec::Error::Malformed);
    for(std::size_t offset=0;offset<8;++offset) {
        auto bad=baseline;bad[offset]^=std::byte{1};Reject(bad,codec::Error::Malformed);
    }
    for(std::uint32_t version:{0u,3u,0xffffffffu}) {
        auto bad=baseline;Put(bad,8,version);Reject(bad,codec::Error::UnsupportedFormat);
    }
    {
        auto ordered=cp::Checkpoint{};ordered.writeSequence=0xFEDCBA9876543210ull;
        RoundTrip(ordered);
        const auto encoded=Encode(ordered);
        const auto sequence=FromHex("1032547698badcfe");
        Check(encoded[8]==std::byte{2} && std::ranges::equal(std::span(encoded).last(8),sequence) &&
              std::ranges::equal(std::span(encoded).subspan(20,baseline.size()-20),std::span(baseline).subspan(20)),
            "sequenced envelope appends only the canonical LE64 order to the original schema payload");
        auto bad=encoded;bad.back()^=std::byte{1};Reject(bad,codec::Error::Corrupt);
        bad=encoded;std::fill(bad.end()-8,bad.end(),std::byte{0});Rechecksum(bad);Reject(bad,codec::Error::Malformed);
        bad=baseline;Put(bad,8,2);Reject(bad,codec::Error::Malformed);
        Reject(std::span(encoded).first(encoded.size()-1),codec::Error::Malformed);
        codec::Error error{};
        Check(codec::Decode(baseline,ordered,error) && ordered.writeSequence==0 && Encode(ordered)==baseline,
            "legacy decode clears stale sequence metadata and round trips original bytes");
    }
    for(std::uint32_t length:{0u,141u,143u,4076u}) {
        auto bad=baseline;Put(bad,12,length);Reject(bad,codec::Error::Malformed);
    }
    for(std::uint32_t length:{4077u,4096u,0xffffffffu}) {
        auto bad=baseline;Put(bad,12,length);Reject(bad,codec::Error::TooLarge);
    }
    auto extra=baseline;extra.push_back(std::byte{0});Reject(extra,codec::Error::Malformed);
    extra.resize(codec::kMaxFileBytes,std::byte{0});Reject(extra,codec::Error::Malformed);
    extra.push_back(std::byte{0});Reject(extra,codec::Error::TooLarge);
    for(std::size_t offset=16;offset<baseline.size();++offset) {
        auto bad=baseline;bad[offset]^=std::byte{1};Reject(bad,codec::Error::Corrupt);
    }
    // Corruption with a recomputed checksum still must pass the typed schema,
    // closed enum set, finite floats, strict bools and story invariants.
    for(std::uint32_t version:{0u,cp::kKitCompassSchema+1,0xffffffffu}) {
        auto bad=baseline;Put(bad,20,version);Rechecksum(bad);Reject(bad,codec::Error::UnsupportedSchema);
    }
    for(std::uint32_t version:{0u,4u,0xffffffffu}) {
        auto bad=baseline;
        Put(bad,24,version);Rechecksum(bad);Reject(bad,codec::Error::UnsupportedContent);
    }
    {
        auto bad=baseline;Put(bad,24,2);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        bad=Encode(Upper());Put(bad,24,2);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        bad=Encode(Endpoint());Put(bad,24,1);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        bad=Encode(Endpoint());Put(bad,28,4);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        bad=Encode(Endpoint());Put(bad,32,static_cast<std::uint32_t>(sim::WorldZoneId::TombExterior));
        Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
    }
    constexpr std::array<std::size_t,18> boolOffsets{44,45,46,47,48,49,50,51,132,133,134,135,136,137,138,139,140,141};
    for(auto offset:boolOffsets) for(unsigned value:{2u,255u}) {
        auto bad=baseline;bad[20+offset]=std::byte(value);Rechecksum(bad);Reject(bad,codec::Error::Malformed);
    }
    for(auto offset:{8u,12u,92u,100u,128u}) {
        auto bad=baseline;Put(bad,20+offset,99);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
    }
    for(auto offset:{16u,20u,24u,28u,32u,52u,56u,60u,64u,68u,72u,76u,80u,84u,88u})
        for(std::uint32_t bits:{0x7fc00000u,0x7f800000u,0xff800000u}) {
            auto bad=baseline;Put(bad,20+offset,bits);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
        }
    for(auto offset:{36u,40u}) {
        auto bad=baseline;Put(bad,20+offset,0);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
    }
    for(auto offset:{44u,45u,46u,47u,48u}) {
        auto bad=baseline;bad[20+offset]=std::byte{0};Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
    }
    auto bad=baseline;Put(bad,116,9);Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint); // queue count
    auto queue=Upper();queue.dialogue.waitingForRaise=false;queue.dialogue.proofAccepted=true;
    queue.dialogue.activeLine=dlg::Line::ReunionProof;queue.dialogue.continuationCount=2;
    queue.dialogue.continuations[0]=dlg::Line::ReunionFirstPiece;queue.dialogue.continuations[1]=dlg::Line::ReunionDepart;
    bad=Encode(queue);Put(bad,120,static_cast<std::uint32_t>(dlg::Line::ReunionDepart));
    Put(bad,124,static_cast<std::uint32_t>(dlg::Line::ReunionFirstPiece));Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint);
    bad=baseline;bad[20+136]=std::byte{1};Rechecksum(bad);Reject(bad,codec::Error::InvalidCheckpoint); // proof without reunion
    const auto invalidEncode=[&](const cp::Checkpoint& c,codec::Error expected) {
        std::vector<std::byte> output{std::byte{17},std::byte{83},std::byte{255}};const auto original=output;
        codec::Error error=codec::Error::None;
        Check(!codec::Encode(c,output,error) && error==expected && output==original,
            "invalid encode leaves the caller's complete byte output untouched");
    };
    auto invalid=cp::Checkpoint{};invalid.schema=cp::kKitCompassSchema+1;invalidEncode(invalid,codec::Error::UnsupportedSchema);
    {
        auto archive=Endpoint();
        archive.schema=cp::kWaysideArchiveSchema;
        archive.contentRevision=cp::kBellwetherContentRevision;
        archive.id=cp::CheckpointId::BellwetherTavern;
        archive.zone=cp::Destination(archive.id);
        archive.position=cp::kBellwetherCheckpointPosition;
        archive.dialogue.hearthLinesResolved=dlg::kHearthLines.size();
        archive.waysideArchive=cp::WaysideArchiveProgress::Open;
        RoundTrip(archive);
        auto encoded=Encode(archive);
        Check(encoded.size()==188 && encoded.back()==std::byte{2},"schema8 appends only the archive progress byte");
        if(encoded.size()==188) {
            encoded.back()=std::byte{3};Rechecksum(encoded);Reject(encoded,codec::Error::InvalidCheckpoint);
        }
        archive.waysideLanternRevealStarted=true;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.schema=cp::kShrineLanternSchema;
        RoundTrip(archive);
        auto reveal=Encode(archive);
        reveal.back()=std::byte{2};Rechecksum(reveal);Reject(reveal,codec::Error::Malformed);
        cp::Checkpoint legacy;
        codec::Error error{};
        Check(codec::Decode(Encode(archive),legacy,error) && !legacy.waysideRegisterRecovered,
            "an older open archive still contains the unclaimed register");
        archive.waysideRegisterRecovered=true;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.schema=cp::kWaysideRegisterSchema;
        RoundTrip(archive);
        auto recovered=Encode(archive);
        recovered.back()=std::byte{2};Rechecksum(recovered);Reject(recovered,codec::Error::Malformed);
        Check(codec::Decode(Encode(archive),legacy,error) && legacy.waysideRegisterRecovered && !legacy.waysideRegisterInterpreted,
            "older collected registers still require presenting to the keeper");
        archive.waysideRegisterInterpreted=true;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.schema=cp::kRegisterInterpretationSchema;
        RoundTrip(archive);
        auto interpreted=Encode(archive);
        Check(codec::Decode(interpreted,legacy,error) && legacy.treasurePurse==cp::TreasurePurse{},
            "legacy interpretation starts with an empty purse and an uncollected reward");
        auto paid=archive;
        Check(paid.treasurePurse.ClaimRegisterReward() && !paid.treasurePurse.ClaimRegisterReward(),
            "the purse accepts its one-time payment exactly once");
        invalidEncode(paid,codec::Error::InvalidCheckpoint);
        paid.schema=cp::kTreasurePurseSchema;
        RoundTrip(paid);
        Check(codec::Decode(Encode(paid),legacy,error) && legacy.treasurePurse==paid.treasurePurse &&
            !legacy.treasurePurse.lanternFittingPurchased,"a legacy purse preserves funds and grants no fitting");
        auto fitted=paid;
        Check(fitted.treasurePurse.BuyLanternFitting() && !fitted.treasurePurse.BuyLanternFitting() &&
            fitted.treasurePurse.coins==cp::TreasurePurse::kRegisterRewardCoins-cp::TreasurePurse::kLanternFittingPrice,
            "the fitting deducts its price only once");
        invalidEncode(fitted,codec::Error::InvalidCheckpoint);
        fitted.schema=cp::kLanternFittingSchema;
        RoundTrip(fitted);
        Check(codec::Decode(Encode(fitted),legacy,error) && !legacy.airWardLearned &&
            legacy.waysideArchive==cp::WaysideArchiveProgress::Open,"legacy equipped saves leave ward preparation available");
        auto ward=archive;
        ward.schema=cp::kAirWardSchema;
        ward.waysideArchive=cp::WaysideArchiveProgress::Restored;
        RoundTrip(ward);
        ward.airWardLearned=true;
        RoundTrip(ward);
        auto badWard=Encode(ward);badWard.back()=std::byte{2};Rechecksum(badWard);
        Reject(badWard,codec::Error::Malformed);
        ward.schema=cp::kLanternFittingSchema;invalidEncode(ward,codec::Error::InvalidCheckpoint);
        ward.schema=cp::kAirWardSchema;
        ward.waysideArchive=cp::WaysideArchiveProgress::Open;invalidEncode(ward,codec::Error::InvalidCheckpoint);
        ward.waysideArchive=cp::WaysideArchiveProgress::Restored;
        ward.waysideRegisterInterpreted=false;invalidEncode(ward,codec::Error::InvalidCheckpoint);
        auto badFitting=Encode(fitted);badFitting.back()=std::byte{2};Rechecksum(badFitting);
        Reject(badFitting,codec::Error::Malformed);
        auto shortFunds=paid.treasurePurse;
        shortFunds.coins=cp::TreasurePurse::kLanternFittingPrice-1;
        const auto beforePurchase=shortFunds;
        Check(!shortFunds.BuyLanternFitting() && shortFunds==beforePurchase,"insufficient funds preserve the purse and equipment");
        auto badReward=Encode(paid);badReward.back()=std::byte{2};Rechecksum(badReward);
        Reject(badReward,codec::Error::Malformed);
        auto tampered=paid;tampered.waysideRegisterInterpreted=false;invalidEncode(tampered,codec::Error::InvalidCheckpoint);
        tampered=paid;tampered.treasurePurse.registerRewardClaimed=false;invalidEncode(tampered,codec::Error::InvalidCheckpoint);
        tampered=paid;tampered.treasurePurse.coins=cp::TreasurePurse::kMaximumCoins+1;
        invalidEncode(tampered,codec::Error::InvalidCheckpoint);
        paid.treasurePurse.coins=0;
        Check(!paid.treasurePurse.CanClaimRegisterReward(),"an empty purse must not erase prior collection");
        RoundTrip(paid);
        interpreted.back()=std::byte{2};Rechecksum(interpreted);Reject(interpreted,codec::Error::Malformed);
        archive.waysideRegisterRecovered=false;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.waysideRegisterRecovered=true;
        archive.waysideLanternRevealStarted=false;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.waysideLanternRevealStarted=true;
        archive.dialogue.tavernLanternLinesStarted=1;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.schema=cp::kTavernLanternExchangeSchema;
        archive.waysideRegisterInterpreted=archive.waysideRegisterRecovered=false;
        for(unsigned line=1;line<=dlg::kTavernLanternExchange.size();++line) {
            archive.dialogue.tavernLanternLinesStarted=line;
            RoundTrip(archive);
        }
        archive.dialogue.tavernLanternLinesStarted=dlg::kTavernLanternExchange.size()+1;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);
        archive.dialogue.tavernLanternLinesStarted=1;
        archive.waysideArchive=cp::WaysideArchiveProgress::Inspected;
        invalidEncode(archive,codec::Error::InvalidCheckpoint);

        auto silver=archive;
        silver.schema=cp::kOrdinarySilverSchema;
        silver.waysideArchive=cp::WaysideArchiveProgress::Open;
        silver.dialogue.tavernConversationLinesResolved=dlg::kTavernConversation.size();
        Check(cp::Validate(silver) && silver.treasurePurse.CollectOrdinarySilver() &&
            silver.treasurePurse.ordinarySilver==cp::OrdinarySilverProgress::Carried,
            "schema18 admits collected silver only after the complete Bellwether exchange");
        RoundTrip(silver);
        auto incompleteSilver=silver;
        incompleteSilver.dialogue.tavernConversationLinesResolved--;
        invalidEncode(incompleteSilver,codec::Error::InvalidCheckpoint);
        incompleteSilver=silver;incompleteSilver.contentRevision=cp::kForestContentRevision;
        invalidEncode(incompleteSilver,codec::Error::InvalidCheckpoint);

        auto soldSilver=silver;
        Check(soldSilver.treasurePurse.SellOrdinarySilver() &&
            soldSilver.treasurePurse.coins==cp::TreasurePurse::kOrdinarySilverSaleCoins &&
            soldSilver.treasurePurse.HasEarnedCoins(),
            "sold silver is an independent persistent source of earned coins");
        RoundTrip(soldSilver);
        auto overpaidSilver=soldSilver;
        ++overpaidSilver.treasurePurse.coins;
        invalidEncode(overpaidSilver,codec::Error::InvalidCheckpoint);
        auto soldAndFitted=soldSilver;
        Check(soldAndFitted.treasurePurse.BuyLanternFitting() && soldAndFitted.treasurePurse.coins==0,
            "silver-only funds can purchase the existing fitting and leave a zero balance");
        RoundTrip(soldAndFitted);

        auto downgrade=soldSilver;
        downgrade.schema=cp::kSalvagerShorePracticeSchema;
        invalidEncode(downgrade,codec::Error::InvalidCheckpoint);
        auto invalidProgress=soldSilver;
        invalidProgress.treasurePurse.ordinarySilver=static_cast<cp::OrdinarySilverProgress>(3);
        invalidEncode(invalidProgress,codec::Error::InvalidCheckpoint);
        auto invalidBytes=Encode(soldSilver);invalidBytes.back()=std::byte{3};Rechecksum(invalidBytes);
        Reject(invalidBytes,codec::Error::InvalidCheckpoint);

        auto oldSeventeen=silver;oldSeventeen.schema=cp::kSalvagerShorePracticeSchema;
        oldSeventeen.treasurePurse.ordinarySilver=cp::OrdinarySilverProgress::Unfound;
        const auto legacyBytes=Encode(oldSeventeen);
        cp::Checkpoint migratedLegacy;
        Check(codec::Decode(legacyBytes,migratedLegacy,error) &&
            migratedLegacy.treasurePurse.ordinarySilver==cp::OrdinarySilverProgress::Unfound &&
            Encode(migratedLegacy)==legacyBytes,
            "schema17 bytes remain unchanged and migrate with ordinary silver unfound");
    }
    invalid=cp::Checkpoint{};invalid.contentRevision=4;invalidEncode(invalid,codec::Error::UnsupportedContent);
    invalid=cp::Checkpoint{};invalid.contentRevision=2;invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    invalid=Upper();invalid.contentRevision=2;invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    invalid=Endpoint();invalid.contentRevision=1;invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    for(unsigned missing=0;missing<7;++missing) {
        invalid=Endpoint();
        if(missing==0)invalid.firstAscentCompleted=false;
        if(missing==1)invalid.dialogue.proofAccepted=false;
        if(missing==2)invalid.dialogue.forestNightConsumed=false;
        if(missing==3)invalid.dialogue.forestWaystoneConsumed=false;
        if(missing==4)invalid.dialogue.forestClueConsumed=false;
        if(missing==5)invalid.dialogue.forestVillageConsumed=false;
        if(missing==6)invalid.dialogue.activeLine=dlg::Line::ForestVillage;
        invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    }
    invalid=Endpoint();invalid.dialogue.continuationCount=1;invalid.dialogue.continuations[0]=dlg::Line::ForestVillage;
    invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    invalid=cp::Checkpoint{};invalid.vitality=0;invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    invalid=queue;invalid.dialogue.continuationCount=9;invalidEncode(invalid,codec::Error::InvalidCheckpoint);
    std::cout<<checks<<" campaign codec checks, "<<failures<<" failures\n";
    return failures?1:0;
}
