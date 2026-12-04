#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "gameplay/ShowcaseRoute.h"
#include "gameplay/traversal/BellwetherEastRoute.h"
#include "gameplay/traversal/BellwetherNorthRoute.h"
#include "gameplay/traversal/BellwetherWestRoute.h"
#include "../../assets/models/world/source/bellwether-tavern-v1/staging.generated.h"

namespace horde::gameplay
{

enum class BellwetherStaffedView : std::uint8_t { None, Room, KeeperReply, LanternGlance, RepeatVisit, DoorClosed, NearbyVisitor };

enum class DevelopmentCombatPose : std::uint8_t
{
    Rest,
    DownwardCutActive,
    UpwardSliceActive,
    ParryActive,
};

enum class DevelopmentRewardPose : std::uint8_t
{
    None,
    HeldHigh,
    HeldLow,
    GlassTransmission,
    MotionExtreme,
};

enum class BellwetherBranchView : std::uint8_t {
    None, Church, Archive, ArchiveOpen, RegisterRecovered, RegisterHandoff, KitIntroduction,
    MillYard, RiverLanding, RigLeakTrial, MillArtificer, MillDriveTested, SalvagerShore, RelicDealerVisit,
    ChurchBendLower, ChurchBendTrail
};

struct DevelopmentCheckpoint
{
    std::int32_t id;
    std::string_view name;
    std::int32_t baseShowcaseCheckpointId;
    float cameraX;
    float cameraZ;
    float yaw;
    float pitch;
    DevelopmentCombatPose combatPose = DevelopmentCombatPose::Rest;
    bool usesGlassFixture = false;
    float glassDepthScale = 1.0f;
    std::array<float, 3u> glassAttenuationColor{{0.72f, 0.90f, 1.0f}};
    float glassAttenuationDistance = 2.4f;
    bool usesProductionRewardProps = false;
    bool productionLanternGlassOnly = false;
    DevelopmentRewardPose rewardPose = DevelopmentRewardPose::None;
    float rewardForwardAngleRadians = 0.0f;
    float rewardStrafeAngleRadians = 0.0f;
    float rewardForwardAngularVelocity = 0.0f;
    float rewardStrafeAngularVelocity = 0.0f;
    std::array<float, 3u> rewardPreviousPivotVelocity{{0.0f, 0.0f, 0.0f}};
    float rewardTorsionAngleRadians = 0.0f;
    float rewardTorsionAngularVelocity = 0.0f;
    bool stagesUnlockedChest = false;
    // Capture framing only; dedicated modelled primary ownership stays mandatory.
    bool primaryArmsMayBeOutsideFrame = false;
    bool primaryHeldItemsMayBeOutsideFrame = false;
    // Explicit development capture only; production encounter defaults stay unchanged.
    bool stagesWaterfallGuards = false;
    std::uint32_t waterfallGuardFixedTicks = 0u;
    bool developmentSupportFixture = false;
    bool developmentWorldRoute = false;
    bool stagedWorldPreparation = false;
    bool stagesRescueExterior = false;
    std::size_t exteriorRouteStation = 2u;
    // Chapter-only diagnostic seed: accepted lethal hit, then real fixed ticks.
    std::uint32_t keeperDeathFixedTicks = 0u;
    bool raisesLanternForCompanion = false;
    // Real fixed-step traversal capture: 1 ascent, 2 folded pull-up,
    // 3 return grip/backoff, 4 second ascent. No authored root teleport.
    std::uint8_t rescueTraversalCapture = 0u;
    bool walksBeyondExteriorStation = false;
    std::size_t bellwetherStations = 0;
    std::uint32_t bellwetherSitTicks = 0;
    std::uint32_t bellwetherAnkleTicks = 0;
    BellwetherBranchView bellwetherBranchView = BellwetherBranchView::None;
    BellwetherStaffedView bellwetherStaffedView = BellwetherStaffedView::None;
    // Real attack-phase staging: yellow windup/contact, red windup/contact, accepted hit.
    std::uint8_t combatFeedbackCapture = 0u;
    std::span<const traversal::BellwetherStation> streetApproach{};
};

// Canonical chapter captures require the same authored scene as the live
// rescue journey. Names are resolved against this closed registry first.
inline constexpr bool DevelopmentCheckpointRequiresAuthoredChapter(
    const DevelopmentCheckpoint& checkpoint) noexcept
{
    return checkpoint.id == 192 || checkpoint.name.starts_with("chapter-") ||
        checkpoint.bellwetherStations!=0 || checkpoint.bellwetherStaffedView!=BellwetherStaffedView::None;
}

inline constexpr std::array<traversal::BellwetherStation,3> kMarketRearApproach{{
    {78.63f,132.44f},{78.71f,137.48f},{77.9f,138.85f}}};
inline constexpr std::array<traversal::BellwetherStation,5> kStoreMarketApproach{{
    {78.63f,132.44f},{77.79f,141.50f},{68.82f,146.22f},{65.85f,151.96f},{63.55f,154.18f}}};
inline constexpr std::array<traversal::BellwetherStation,4> kGardenHomeApproach{{
    {50.f,119.f},{47.f,120.05f},{44.6f,118.2f},{43.f,118.2f}}};
inline constexpr std::array<traversal::BellwetherStation,8> kMillGrindingRoomApproach{{
    traversal::kBellwetherMillApproach[1],traversal::kBellwetherMillApproach[2],
    traversal::kBellwetherMillApproach[3],traversal::kBellwetherMillApproach[4],
    {116.85f,113.2f},{118.85f,113.2f},{122.4f,113.2f},{125.15f,112.1f}}};
inline constexpr std::array<traversal::BellwetherStation,9> kChurchNaveApproach{{
    traversal::kBellwetherNorthApproach[1],traversal::kBellwetherNorthApproach[2],
    traversal::kBellwetherNorthApproach[3],traversal::kBellwetherNorthApproach[4],
    traversal::kBellwetherChurchApproach[0],traversal::kBellwetherRecordKeeperApproach,
    {76.3f,75.2f},{76.3f,73.2f},{76.3f,68.f}}};
inline constexpr std::array<traversal::BellwetherStation,10> kSmithWorkshopApproach{{
    {82.3f,131.7f},{86.8f,138.5f},{89.7f,145.f},{91.15f,150.f},{93.15f,151.64f},
    {94.72f,152.03f},{94.66f,154.05f},{96.65f,155.2f},{98.65f,155.2f},{100.5f,155.2f}}};
inline constexpr std::array<DevelopmentCheckpoint, 167u> kDevelopmentCheckpoints{{
    {.id=234,.name="attack-ring-yellow-windup",.baseShowcaseCheckpointId=12,
     .cameraX=-3.4f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.05f,.combatFeedbackCapture=1u},
    {.id=235,.name="attack-ring-yellow-contact",.baseShowcaseCheckpointId=12,
     .cameraX=-3.4f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.05f,.combatFeedbackCapture=2u},
    {.id=236,.name="attack-ring-red-windup",.baseShowcaseCheckpointId=9,
     .cameraX=-31.2f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.05f,.combatFeedbackCapture=3u},
    {.id=237,.name="attack-ring-red-contact",.baseShowcaseCheckpointId=9,
     .cameraX=-31.2f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.05f,.combatFeedbackCapture=4u},
    {.id=238,.name="enemy-hit-fragments",.baseShowcaseCheckpointId=12,
     .cameraX=-3.4f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.05f,.combatFeedbackCapture=5u},
    // Frozen retention witnesses only. Same bounded source pocket, opposite
    // corridor views; normal cameras, collision and story state are unchanged.
    {.id=230,.name="chapter-forest-retention-west",.baseShowcaseCheckpointId=11,
     .cameraX=-22.f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=.014f,
     .rewardPose=DevelopmentRewardPose::HeldHigh,.keeperDeathFixedTicks=240u},
    {.id=231,.name="chapter-forest-retention-east",.baseShowcaseCheckpointId=11,
     .cameraX=-22.f,.cameraZ=-15.2f,.yaw=1.57079632679f,.pitch=.014f,
     .rewardPose=DevelopmentRewardPose::HeldHigh,.keeperDeathFixedTicks=240u},
    // F04 vista acceptance: same staged-route fixture and level framing as
    // centre 203, with a 45-degree look to either side. No release camera change.
    {.id=228,.name="chapter-forest-lookout-left",.baseShowcaseCheckpointId=11,
     .cameraX=13.3f,.cameraZ=36.2f,.yaw=1.7246018366f,.pitch=-.15f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u},
    {.id=229,.name="chapter-forest-lookout-right",.baseShowcaseCheckpointId=11,
     .cameraX=13.3f,.cameraZ=36.2f,.yaw=3.2953981634f,.pitch=-.15f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u},
    // F03 inspection only: the existing ascent/walk reaches station 6. Look
    // along the actual outgoing/incoming trail before authoring its story cue.
    {.id=226,.name="chapter-forest-clue-forward",.baseShowcaseCheckpointId=11,
     .cameraX=-3.7f,.cameraZ=20.2f,.yaw=2.32590073027f,.pitch=-0.30f,
     .stagesRescueExterior=true,.exteriorRouteStation=6u,.keeperDeathFixedTicks=240u},
    {.id=227,.name="chapter-forest-clue-reverse",.baseShowcaseCheckpointId=11,
     .cameraX=-3.7f,.cameraZ=20.2f,.yaw=-1.22777238637f,.pitch=-0.30f,
     .stagesRescueExterior=true,.exteriorRouteStation=6u,.keeperDeathFixedTicks=240u},
    // Fixed accepted-route positions looking toward one owned pine. Debug
    // source comparisons only; no automatic distance-LOD or route extension.
    {.id=223,.name="chapter-pine-near",.baseShowcaseCheckpointId=11,
     .cameraX=-17.7f,.cameraZ=15.2f,.yaw=-2.068f,.pitch=.28f,
     .stagesRescueExterior=true,.exteriorRouteStation=5u,.keeperDeathFixedTicks=240u},
    {.id=224,.name="chapter-pine-mid",.baseShowcaseCheckpointId=11,
     .cameraX=-15.7f,.cameraZ=.2f,.yaw=-2.781f,.pitch=.18f,
     .stagesRescueExterior=true,.exteriorRouteStation=4u,.keeperDeathFixedTicks=240u},
    {.id=225,.name="chapter-pine-far",.baseShowcaseCheckpointId=11,
     .cameraX=-28.7f,.cameraZ=-5.8f,.yaw=2.876f,.pitch=.14f,
     .stagesRescueExterior=true,.exteriorRouteStation=3u,.keeperDeathFixedTicks=240u},
    // Actual fixed-step mist states; body dissolve checkpoints below have
    // earlier clocks and must not stand in for halfway/zero mist evidence.
    {.id=221,.name="chapter-keeper-mist-fading",.baseShowcaseCheckpointId=10,
     .cameraX=-31.9f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.35f,
     .keeperDeathFixedTicks=268u},
    {.id=222,.name="chapter-keeper-mist-cleared",.baseShowcaseCheckpointId=10,
     .cameraX=-31.9f,.cameraZ=-15.2f,.yaw=-1.57079632679f,.pitch=-.35f,
     .keeperDeathFixedTicks=300u},
    {.id=218,.name="chapter-niche-rect",.baseShowcaseCheckpointId=11,
     .cameraX=-0.40f,.cameraZ=-0.70f,.yaw=-1.57079632679f,.pitch=-0.32f,
     .usesProductionRewardProps=true,.rewardPose=DevelopmentRewardPose::HeldHigh},
    {.id=219,.name="chapter-niche-arch",.baseShowcaseCheckpointId=11,
     .cameraX=-0.40f,.cameraZ=-2.60f,.yaw=-1.57079632679f,.pitch=-0.32f,
     .usesProductionRewardProps=true,.rewardPose=DevelopmentRewardPose::HeldHigh},
    {.id=220,.name="chapter-niche-east",.baseShowcaseCheckpointId=11,
     .cameraX=4.55f,.cameraZ=-12.40f,.yaw=1.57079632679f,.pitch=-0.32f,
     .usesProductionRewardProps=true,.rewardPose=DevelopmentRewardPose::HeldHigh},
    {.id=216,.name="chapter-lantern-side-wall-high",.baseShowcaseCheckpointId=11,
     .cameraX=-16.0f,.cameraZ=-13.84f,.yaw=-1.57079632679f,.pitch=-.05f,
     .usesProductionRewardProps=true,.rewardPose=DevelopmentRewardPose::HeldHigh},
    {.id=217,.name="chapter-lantern-side-wall-low",.baseShowcaseCheckpointId=11,
     .cameraX=-16.0f,.cameraZ=-13.84f,.yaw=-1.57079632679f,.pitch=-.05f,
     .usesProductionRewardProps=true,.rewardPose=DevelopmentRewardPose::HeldLow},
    {.id=215,.name="chapter-deadwood-bank",.baseShowcaseCheckpointId=11,
     .cameraX=-28.7f,.cameraZ=-5.8f,.yaw=.55f,.pitch=.18f,
     .stagesRescueExterior=true,.exteriorRouteStation=3u},
    {.id=214,.name="chapter-understory-close",.baseShowcaseCheckpointId=11,
     .cameraX=-17.7f,.cameraZ=15.2f,.yaw=1.15f,.pitch=.10f,
     .stagesRescueExterior=true,.exteriorRouteStation=5u},
    {.id=210,.name="chapter-stake-ascent",.baseShowcaseCheckpointId=11,
     .cameraX=-33.7f,.cameraZ=-15.2f,.yaw=2.35619449f,.pitch=-.32f,
     .stagesRescueExterior=true,.rescueTraversalCapture=1u},
    {.id=211,.name="chapter-stake-pullup",.baseShowcaseCheckpointId=11,
     .cameraX=-33.7f,.cameraZ=-15.2f,.yaw=2.35619449f,.pitch=-.32f,
     .stagesRescueExterior=true,.rescueTraversalCapture=2u},
    {.id=212,.name="chapter-stake-descent",.baseShowcaseCheckpointId=11,
     .cameraX=-33.7f,.cameraZ=-14.6f,.yaw=1.57079632679f,.pitch=-.32f,
     .stagesRescueExterior=true,.rescueTraversalCapture=3u},
    {.id=213,.name="chapter-stake-repeat-ascent",.baseShowcaseCheckpointId=11,
     .cameraX=-33.7f,.cameraZ=-15.2f,.yaw=2.35619449f,.pitch=-.32f,
     .stagesRescueExterior=true,.rescueTraversalCapture=4u},
    {.id = 208, .name = "chapter-kit-departure", .baseShowcaseCheckpointId = 11,
     .cameraX = -28.7f, .cameraZ = -5.8f, .yaw = 1.57079632679f, .pitch = -0.10f,
     .stagesRescueExterior = true, .exteriorRouteStation = 3u, .keeperDeathFixedTicks = 240u,
     .raisesLanternForCompanion = true},
    {.id = 207, .name = "chapter-kit-reunion", .baseShowcaseCheckpointId = 11,
     .cameraX = -28.7f, .cameraZ = -5.8f, .yaw = 1.57079632679f, .pitch = -0.10f,
     .stagesRescueExterior = true, .exteriorRouteStation = 3u, .keeperDeathFixedTicks = 240u},
    {.id = 204, .name = "chapter-keeper-death-held", .baseShowcaseCheckpointId = 10,
     .cameraX = -31.9f, .cameraZ = -15.2f, .yaw = -1.57079632679f, .pitch = -0.35f,
     .keeperDeathFixedTicks = 193u},
    {.id = 205, .name = "chapter-keeper-death-dissolve", .baseShowcaseCheckpointId = 10,
     .cameraX = -31.9f, .cameraZ = -15.2f, .yaw = -1.57079632679f, .pitch = -0.35f,
     .keeperDeathFixedTicks = 216u},
    {.id = 206, .name = "chapter-keeper-death-retired", .baseShowcaseCheckpointId = 10,
     .cameraX = -31.9f, .cameraZ = -15.2f, .yaw = -1.57079632679f, .pitch = -0.35f,
     .keeperDeathFixedTicks = 240u},
    // Current exterior inspections use the same accepted-death seed as the
    // reunion, so their real walk consumes the current bounded STEP motor.
    // Historical showcase imports retain their separate legacy movement rules.
    {.id = 201, .name = "chapter-forest-first-bend", .baseShowcaseCheckpointId = 11,
     .cameraX = -15.7f, .cameraZ = .2f, .yaw = -3.009f, .pitch = -0.15f,
     .stagesRescueExterior = true, .exteriorRouteStation = 4u, .keeperDeathFixedTicks = 240u},
    {.id = 202, .name = "chapter-forest-second-bend", .baseShowcaseCheckpointId = 11,
     .cameraX = -17.7f, .cameraZ = 15.2f, .yaw = 1.914f, .pitch = -0.15f,
     .stagesRescueExterior = true, .exteriorRouteStation = 5u, .keeperDeathFixedTicks = 240u},
    {.id=232,.name="chapter-demo-endpoint",.baseShowcaseCheckpointId=11,
     .cameraX=22.3f,.cameraZ=50.2f,.yaw=2.57f,.pitch=-.10f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,.walksBeyondExteriorStation=true},
    {.id=233,.name="chapter-demo-endpoint-return",.baseShowcaseCheckpointId=11,
     .cameraX=22.3f,.cameraZ=50.2f,.yaw=-.57f,.pitch=-.30f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,.walksBeyondExteriorStation=true},
    {.id = 203, .name = "chapter-forest-lookout", .baseShowcaseCheckpointId = 11,
     .cameraX = 13.3f, .cameraZ = 36.2f, .yaw = 2.51f, .pitch = -0.15f,
     .stagesRescueExterior = true, .exteriorRouteStation = 7u, .keeperDeathFixedTicks = 240u},
    // Matched player-foot market review: both views walk the ordinary route to
    // the shared customer apron, stop at the same supported position, then turn.
    {.id=357,.name="bellwether-market-customer",.baseShowcaseCheckpointId=11,
     .cameraX=73.5f,.cameraZ=131.5f,.yaw=3.14159265359f,.pitch=-.03f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1},
    {.id=401,.name="bellwether-well-player-view",.baseShowcaseCheckpointId=11,
     .cameraX=78.0743f,.cameraZ=129.9191f,.yaw=6.20f,.pitch=-.31f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1},
    {.id=402,.name="bellwether-wares-player-view",.baseShowcaseCheckpointId=11,
     .cameraX=75.2321f,.cameraZ=133.5588f,.yaw=3.36999f,.pitch=-.306f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1},
    {.id=403,.name="bellwether-cloth-player-view",.baseShowcaseCheckpointId=11,
     .cameraX=75.8976f,.cameraZ=138.5071f,.yaw=6.32919f,.pitch=-.1128f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1,
     .streetApproach=kMarketRearApproach},
    {.id=404,.name="bellwether-store-player-view",.baseShowcaseCheckpointId=11,
     .cameraX=58.5255f,.cameraZ=143.407f,.yaw=3.4024f,.pitch=.01f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1,
     .streetApproach=std::span(kStoreMarketApproach).first(3)},
    {.id=405,.name="bellwether-store-stockroom",.baseShowcaseCheckpointId=11,
     .cameraX=58.65f,.cameraZ=154.20f,.yaw=-2.45f,.pitch=-.12f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1,
     .streetApproach=kStoreMarketApproach},
    {.id=406,.name="bellwether-garden-house-interior",.baseShowcaseCheckpointId=11,
     .cameraX=38.3f,.cameraZ=118.2f,.yaw=-1.04f,.pitch=-.12f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=6,.streetApproach=kGardenHomeApproach},
    {.id=407,.name="bellwether-mill-grinding-room",.baseShowcaseCheckpointId=11,
     .cameraX=125.15f,.cameraZ=112.1f,.yaw=1.33f,.pitch=-.07f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .streetApproach=kMillGrindingRoomApproach},
    {.id=408,.name="bellwether-church-nave",.baseShowcaseCheckpointId=11,
     .cameraX=76.3f,.cameraZ=62.f,.yaw=0.f,.pitch=-.04f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .streetApproach=kChurchNaveApproach},
    {.id=409,.name="bellwether-smith-workshop",.baseShowcaseCheckpointId=11,
     .cameraX=104.10f,.cameraZ=155.2f,.yaw=1.03f,.pitch=-.10f,
     .stagesRescueExterior=true,.exteriorRouteStation=7,.keeperDeathFixedTicks=240,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .streetApproach=kSmithWorkshopApproach},
    {.id=358,.name="bellwether-market-tavern-return",.baseShowcaseCheckpointId=11,
     .cameraX=73.5f,.cameraZ=131.5f,.yaw=.535f,.pitch=-.03f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherWestJunction+1},
    {.id=352,.name="bellwether-provisions-frontage",.baseShowcaseCheckpointId=11,
     .cameraX=31.3f,.cameraZ=82.2f,.yaw=3.03f,.pitch=-.037f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .bellwetherStations=traversal::kBellwetherChurchJunction+1},
    {.id=353,.name="bellwether-garden-frontage",.baseShowcaseCheckpointId=11,
     .cameraX=50.f,.cameraZ=119.f,.yaw=-1.45f,.pitch=-.07f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=6},
    {.id=354,.name="bellwether-ledger-window",.baseShowcaseCheckpointId=11,
     .cameraX=44.f,.cameraZ=99.6f,.yaw=-1.61f,.pitch=.09f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=5},
    {.id=350,.name="bellwether-square-frontage",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherWestJunction].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherWestJunction].z,
     .yaw=-.35f,.pitch=.02f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherWestJunction+1},
    {.id=351,.name="bellwether-square-waymarker",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherWestJunction-1].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherWestJunction-1].z,
     .yaw=1.08f,.pitch=.08f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherWestJunction},
    {.id=320,.name="bellwether-south-approach",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthApproachStation].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthApproachStation].z,
     .yaw=0,.pitch=-.23f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherSouthApproachStation+1},
    {.id=321,.name="bellwether-tavern-hearth",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute.back().x,
     .cameraZ=traversal::kBellwetherTavernRoute.back().z,
     .yaw=-.79f,.pitch=-.27f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherTavernRoute.size()},
    {.id=322,.name="bellwether-kit-lowering",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kConversation[0],.cameraZ=bellwether::kConversation[2],
     .yaw=-1.40f,.pitch=-.22f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherTavernRoute.size(),.bellwetherSitTicks=41u},
    {.id=323,.name="bellwether-kit-seated",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kConversation[0],.cameraZ=bellwether::kConversation[2],
     .yaw=-1.40f,.pitch=-.22f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherTavernRoute.size(),.bellwetherSitTicks=100u},
    {.id=324,.name="bellwether-kit-ankle-catch",.baseShowcaseCheckpointId=11,
     .cameraX=61.0f,.cameraZ=110.4f,.yaw=-.66f,.pitch=-.20f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .bellwetherStations=traversal::kBellwetherAnkleStation+1,.bellwetherAnkleTicks=20u},
    {.id=325,.name="bellwether-tavern-window",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthDoorStation+1].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthDoorStation+1].z,
     .yaw=2.43f,.pitch=.08f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherSouthDoorStation+2},
    // Walking-height B01 taproom view aimed between the adjacent south windows.
    {.id=359,.name="bellwether-tavern-south-windows",.baseShowcaseCheckpointId=11,
     .cameraX=84.95f,.cameraZ=115.80f,.yaw=2.13f,.pitch=.08f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherTavernRoute.size()},
    {.id=339,.name="bellwether-south-door-closed",.baseShowcaseCheckpointId=11,
     .cameraX=82.3f,.cameraZ=120.93f,.yaw=0.f,.pitch=.05f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherTavernRoute.size(),.bellwetherSitTicks=120u,
     .bellwetherStaffedView=BellwetherStaffedView::DoorClosed},
    {.id=326,.name="bellwether-staffed-room",.baseShowcaseCheckpointId=11,
     .cameraX=83.97f,.cameraZ=114.04f,.yaw=-.14f,.pitch=-.11f,.stagesRescueExterior=true,
     .bellwetherStaffedView=BellwetherStaffedView::Room},
    {.id=355,.name="bellwether-keeper-nearby-visitor",.baseShowcaseCheckpointId=11,
     .cameraX=85.5f,.cameraZ=107.5f,.yaw=3.05f,.pitch=-.08f,.stagesRescueExterior=true,
     .bellwetherStaffedView=BellwetherStaffedView::NearbyVisitor},
    {.id=356,.name="bellwether-kit-nearby-visitor",.baseShowcaseCheckpointId=11,
     .cameraX=83.73f,.cameraZ=108.24f,.yaw=-.97f,.pitch=-.28f,.stagesRescueExterior=true,
     .bellwetherStaffedView=BellwetherStaffedView::NearbyVisitor},
    {.id=327,.name="bellwether-keeper-reply",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kConversation[0],.cameraZ=bellwether::kConversation[2],
     .yaw=2.47f,.pitch=-.08f,.stagesRescueExterior=true,
     .bellwetherStaffedView=BellwetherStaffedView::KeeperReply},
    {.id=328,.name="bellwether-kit-lantern-glance",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kConversation[0],.cameraZ=bellwether::kConversation[2],
     .yaw=-1.40f,.pitch=-.22f,.stagesRescueExterior=true,
     .bellwetherStaffedView=BellwetherStaffedView::LanternGlance},
    {.id=329,.name="bellwether-repeat-visit",.baseShowcaseCheckpointId=11,
     .cameraX=83.97f,.cameraZ=114.04f,.yaw=-.14f,.pitch=-.11f,.stagesRescueExterior=true,
     .bellwetherStations=traversal::kBellwetherTavernRoute.size(),.bellwetherSitTicks=100u,
     .bellwetherStaffedView=BellwetherStaffedView::RepeatVisit},
    {.id=330,.name="bellwether-church-waymarker",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherChurchJunction].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherChurchJunction].z,
     .yaw=1.54f,.pitch=-.08f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1},
    {.id=362,.name="bellwether-church-sign-from-square",.baseShowcaseCheckpointId=11,
     .cameraX=37.40f,.cameraZ=85.75f,.yaw=-.646f,.pitch=-.06f,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,.keeperDeathFixedTicks=240u,
     .walksBeyondExteriorStation=true,.bellwetherStations=traversal::kBellwetherChurchJunction+1},
    {.id=331,.name="bellwether-wayside-archive",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kWaysideInspection[0],.cameraZ=bellwether::kWaysideInspection[2],
     .yaw=0.f,.pitch=-.12f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::Archive},
    {.id=332,.name="bellwether-wayside-archive-open",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kWaysideInspection[0],.cameraZ=bellwether::kWaysideInspection[2],
     .yaw=0.f,.pitch=-.12f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::ArchiveOpen},
    {.id=333,.name="bellwether-wayside-register-recovered",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kWaysideInspection[0],.cameraZ=bellwether::kWaysideInspection[2],
     .yaw=0.f,.pitch=-.12f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RegisterRecovered},
    {.id=334,.name="bellwether-church-approach",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRecordKeeperMark.x,.cameraZ=traversal::kBellwetherRecordKeeperMark.z,
     .yaw=-1.57f,.pitch=-.24f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::Church},
    {.id=360,.name="bellwether-church-bend-lower",.baseShowcaseCheckpointId=11,
     .cameraX=67.1f,.cameraZ=80.6f,.yaw=.16f,.pitch=.08f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::ChurchBendLower},
    {.id=361,.name="bellwether-church-bend-trail",.baseShowcaseCheckpointId=11,
     .cameraX=63.0f,.cameraZ=68.7f,.yaw=2.50f,.pitch=-.15f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::ChurchBendTrail},
    {.id=341,.name="bellwether-mill-yard",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherMillYardView.x,.cameraZ=traversal::kBellwetherMillYardView.z,
     .yaw=1.76f,.pitch=-.21f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::MillYard},
    {.id=344,.name="bellwether-mill-artificer",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherMillArtificerView.x,.cameraZ=traversal::kBellwetherMillArtificerView.z,
     .yaw=1.64f,.pitch=-.32f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::MillArtificer},
    {.id=345,.name="bellwether-mill-drive-tested",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherMillArtificerView.x,.cameraZ=traversal::kBellwetherMillArtificerView.z,
     .yaw=1.64f,.pitch=-.32f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::MillDriveTested},
    // Frame the resident at conversation distance. Keep dedicated primary ownership.
    {.id=346,.name="bellwether-salvager-shore",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherSalvagerMark.x,.cameraZ=traversal::kBellwetherSalvagerMark.z,
     .yaw=-.08f,.pitch=-.17f,.primaryArmsMayBeOutsideFrame=true,.primaryHeldItemsMayBeOutsideFrame=true,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::SalvagerShore},
    {.id=348,.name="bellwether-relic-dealer",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRelicDealerApproach.x,.cameraZ=traversal::kBellwetherRelicDealerApproach.z,
     .yaw=traversal::kBellwetherRelicDealerApproachYaw,.pitch=-.14f,
     .primaryArmsMayBeOutsideFrame=true,.primaryHeldItemsMayBeOutsideFrame=true,
     .stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherWestJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RelicDealerVisit},
    {.id=342,.name="bellwether-river-landing",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRiverLandingView.x,.cameraZ=traversal::kBellwetherRiverLandingView.z,
     .yaw=1.68f,.pitch=-.28f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RiverLanding},
    {.id=343,.name="bellwether-rig-leak-trial",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRiverLandingView.x,.cameraZ=traversal::kBellwetherRiverLandingView.z,
     .yaw=1.68f,.pitch=-.28f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherMillJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RigLeakTrial},
    {.id=335,.name="bellwether-record-keeper-handoff",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRecordKeeperApproach.x,.cameraZ=traversal::kBellwetherRecordKeeperApproach.z,
     .yaw=1.57079632679f,.pitch=-.07f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RegisterHandoff},
    {.id=340,.name="bellwether-record-keeper-listener",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherRecordKeeperApproach.x,.cameraZ=traversal::kBellwetherRecordKeeperApproach.z+.66f,
     .yaw=1.20f,.pitch=-.07f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::RegisterHandoff},
    {.id=336,.name="bellwether-return-to-kit",.baseShowcaseCheckpointId=11,
     .cameraX=bellwether::kConversation[0],.cameraZ=bellwether::kConversation[2],
     .yaw=-1.40f,.pitch=-.22f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherChurchJunction+1,
     .bellwetherBranchView=BellwetherBranchView::KitIntroduction},
    {.id=338,.name="bellwether-south-door",.baseShowcaseCheckpointId=11,
     .cameraX=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthDoorStation+1].x,
     .cameraZ=traversal::kBellwetherTavernRoute[traversal::kBellwetherSouthDoorStation+1].z,
     .yaw=-2.89f,.pitch=-.07f,.stagesRescueExterior=true,.exteriorRouteStation=7u,
     .keeperDeathFixedTicks=240u,.bellwetherStations=traversal::kBellwetherSouthDoorStation+2},
    {.id = 198, .name = "chapter-stone-portal-front", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.0f, .cameraZ = -4.9f, .yaw = 0, .pitch = -0.15f},
    {.id = 199, .name = "chapter-stone-portal-rear", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.0f, .cameraZ = -7.8f, .yaw = 3.14159265359f, .pitch = -0.15f},
    {.id = 200, .name = "chapter-stone-wall-corner", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.65f, .cameraZ = -4.9f, .yaw = 0.55f, .pitch = -0.15f},
    {.id = 190, .name = "world-route", .baseShowcaseCheckpointId = 0,
     .cameraX = -33.7f, .cameraZ = -20.8f, .yaw = 3.14159265359f, .pitch = -0.05f,
     .developmentWorldRoute = true},
    {.id = 191, .name = "world-route-staged", .baseShowcaseCheckpointId = 0,
     .cameraX = -33.7f, .cameraZ = -20.8f, .yaw = 3.14159265359f, .pitch = -0.05f,
     .developmentWorldRoute = true, .stagedWorldPreparation = true},
    {.id = 192, .name = "rescue-journey-start", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.0f, .cameraZ = 1.85f, .yaw = 3.14159265359f, .pitch = -0.05f},
    {.id = 193, .name = "chapter-landing-north", .baseShowcaseCheckpointId = 11,
     .cameraX = -33.7f, .cameraZ = -12.8f, .yaw = 0, .pitch = -0.15f, .stagesRescueExterior = true},
    {.id = 194, .name = "chapter-landing-east", .baseShowcaseCheckpointId = 11,
     .cameraX = -33.7f, .cameraZ = -12.8f, .yaw = 1.57079632679f, .pitch = -0.15f, .stagesRescueExterior = true},
    {.id = 195, .name = "chapter-landing-south", .baseShowcaseCheckpointId = 11,
     .cameraX = -33.7f, .cameraZ = -12.8f, .yaw = 3.14159265359f, .pitch = -0.15f, .stagesRescueExterior = true},
    {.id = 196, .name = "chapter-landing-west", .baseShowcaseCheckpointId = 11,
     .cameraX = -33.7f, .cameraZ = -12.8f, .yaw = -1.57079632679f, .pitch = -0.15f, .stagesRescueExterior = true},
    {.id = 197, .name = "chapter-landing-shaft", .baseShowcaseCheckpointId = 11,
     .cameraX = -33.7f, .cameraZ = -12.8f, .yaw = 0, .pitch = -0.65f, .stagesRescueExterior = true},
    {.id = 170, .name = "vertical-proof-ground", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.0f, .cameraZ = 1.85f, .yaw = 0.0f, .pitch = -0.05f,
     .developmentSupportFixture = true},
    {.id = 171, .name = "vertical-proof-raised", .baseShowcaseCheckpointId = 0,
     .cameraX = 0.0f, .cameraZ = 0.0f, .yaw = 0.0f, .pitch = -0.05f,
     .developmentSupportFixture = true},
    {100, "pbr-sword-closeup", 0, 0.0f, 1.85f, 0.0f, -0.18f},
    {101, "pbr-torch-fire", 0, 0.0f, 1.85f, 0.0f, -0.14f},
    {102, "player-body-grips", 0, 0.0f, 1.85f, 0.0f, -0.32f},
    {103, "player-body-forward", 0, 0.0f, 1.85f, 0.0f, -0.05f},
    {104, "player-fallback-forward", 0, 0.0f, 1.85f, 0.0f, -0.05f},
    {105, "player-fallback-grips", 0, 0.0f, 1.85f, 0.0f, -0.32f},
    {106, "player-body-owner-feedback", 0, 0.0f, 1.85f, 0.0f, -0.28f},
    {107, "player-body-downward-cut", 0, 0.0f, 1.85f, 0.0f, -0.28f,
     DevelopmentCombatPose::DownwardCutActive},
    {108, "player-body-upward-slice", 0, 0.0f, 1.85f, 0.0f, -0.28f,
     DevelopmentCombatPose::UpwardSliceActive},
    {109, "glass-transport", 4, -7.60f, -15.20f, -1.57079632679f, -0.05f,
     DevelopmentCombatPose::Rest, true},
    {110, "glass-fire-transport", 0, -7.60f, -15.20f, -1.57079632679f, -0.05f,
     DevelopmentCombatPose::Rest, true},
    {111, "glass-tinted-transport", 0, -7.60f, -15.20f, -1.57079632679f, -0.05f,
     DevelopmentCombatPose::Rest, true, 1.0f, {{0.12f, 0.82f, 0.28f}}, 0.30f},
    {112, "glass-millimetre-closed", 4, -7.60f, -15.20f, -1.57079632679f, -0.05f,
     DevelopmentCombatPose::Rest, true, 0.005f},
    {113, "glass-edge-fresnel", 4, -7.60f, -13.25f, -0.65f, -0.05f,
     DevelopmentCombatPose::Rest, true},
    {.id = 114,
     .name = "lantern-chest-unlock",
     .baseShowcaseCheckpointId = 5,
     .cameraX = kRewardChestRoutePosition.x + 1.85f,
     .cameraZ = kRewardChestRoutePosition.z,
     .yaw = -1.57079632679f,
     .pitch = -0.35f,
     .usesProductionRewardProps = true,
     .stagesUnlockedChest = true},
    {115, "lantern-glass-production", 5,
     kRewardChestRoutePosition.x + 1.85f, kRewardChestRoutePosition.z,
     -1.57079632679f, -0.35f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, true},
    {116, "lantern-held-high", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    {117, "lantern-held-low", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow},
    {118, "lantern-glass-transmission", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::GlassTransmission, 0.30f, -0.16f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, 0.12f, -0.40f},
    {119, "lantern-motion-extreme", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::MotionExtreme, 0.82f, -0.42f,
     2.40f, -1.60f, {{3.8f, 0.25f, -2.2f}}, 0.28f, -0.90f},
    {120, "lantern-sweep-high-forward", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, 0.78539816339f, 0.0f},
    {121, "lantern-sweep-high-backward", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, -0.78539816339f, 0.0f},
    {122, "lantern-sweep-high-left", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, 0.0f, 0.78539816339f},
    {123, "lantern-sweep-high-right", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, 0.0f, -0.78539816339f},
    {124, "lantern-sweep-high-diagonal", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, 0.678f, 0.678f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, 0.34906585040f, 0.0f},
    {125, "lantern-sweep-high-opposite", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, -0.678f, -0.678f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, -0.34906585040f, 0.0f},
    {126, "lantern-sweep-low-forward", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, 0.78539816339f, 0.0f},
    {127, "lantern-sweep-low-backward", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, -0.78539816339f, 0.0f},
    {128, "lantern-sweep-low-left", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, 0.0f, 0.78539816339f},
    {129, "lantern-sweep-low-right", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, 0.0f, -0.78539816339f},
    {130, "lantern-sweep-high-alt-camera", 5, -10.78f, -15.35f, -1.30f, -0.34f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh, 0.45f, 0.45f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, 0.20f, 0.60f},
    {131, "lantern-sweep-low-alt-camera", 5, -10.30f, -15.00f, -2.05f, -0.14f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, -0.45f, 0.45f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, -0.20f, -0.60f},
    {132, "lantern-wall-high", 2, 0.0f, -9.70f, 0.0f, -0.08f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    {133, "lantern-wall-low", 2, 0.0f, -9.70f, 0.0f, -0.08f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow, 0.0f, 0.52359877560f,
     0.0f, 0.0f, {{0.0f, 0.0f, 0.0f}}, 0.34906585040f, 0.0f},
    {134, "lantern-held-look-up", 5, -10.65f, -15.20f,
     -1.57079632679f, 0.28f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    {135, "lantern-chest-held-high", 10,
     kRewardChestRoutePosition.x + 1.30f, kRewardChestRoutePosition.z,
     -1.57079632679f, -0.05f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    {136, "player-viewmodel-grips", 0, 0.0f, 1.85f, 0.0f, -0.32f},
    {137, "player-viewmodel-forward", 0, 0.0f, 1.85f, 0.0f, -0.05f},
    {138, "player-viewmodel-downward-cut", 0, 0.0f, 1.85f, 0.0f, -0.28f,
     DevelopmentCombatPose::DownwardCutActive},
    {139, "player-viewmodel-upward-slice", 0, 0.0f, 1.85f, 0.0f, -0.28f,
     DevelopmentCombatPose::UpwardSliceActive},
    {140, "player-viewmodel-look-up", 0, 0.0f, 1.85f, 0.0f, 0.28f},
    {141, "player-viewmodel-look-down", 0, 0.0f, 1.85f, 0.0f, -0.32f},
    {142, "player-viewmodel-lantern-high", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    {143, "player-viewmodel-lantern-low", 5, -10.65f, -15.20f, -1.57079632679f, -0.30f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow},
    {144, "player-viewmodel-lantern-low-parry", 5, -10.65f, -15.20f,
     -1.57079632679f, -0.30f,
     DevelopmentCombatPose::ParryActive, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow},
    {145, "player-viewmodel-lantern-low-look-down", 5, -10.65f, -15.20f,
     -1.57079632679f, -0.32f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldLow},
    {146, "player-viewmodel-lantern-high-look-up", 5, -10.65f, -15.20f,
     -1.57079632679f, 0.28f,
     DevelopmentCombatPose::Rest, false, 1.0f, {{0.72f, 0.90f, 1.0f}}, 2.4f,
     true, false, DevelopmentRewardPose::HeldHigh},
    // Source-anchored layout identity views; fresh checkpoint two keeps the
    // ordinary held torch/player state for C/D/A/B without fixture overrides.
    // A farther stand-off reduces ordinary wall-clearance retraction in this
    // level identity view; native arm ownership/visibility stays capture-gated.
    {147, "layout-c-wall-panel", 2, 2.55f, -10.60f, 3.14159265359f, 0.0f},
    {148, "layout-d-entry-breach", 2, 0.0f, -2.55f, 0.0f, 0.28f},
    // The legal upward view shows A's lower aperture and deep inner wall;
    // its 5.6 m rim is beyond this camera's accepted pitch/FOV, unlike B.
    {149, "layout-a-waterfall-own-hole", 2, -1.15f, -15.20f, -1.57079632679f, 0.28f},
    {150, "layout-b-large-skylight", 2, -6.50f, -15.20f, 1.57079632679f, 0.28f},
    {151, "layout-e-finale-opening", 11, -35.30f, -15.20f, 1.57079632679f, 0.28f},
    // C147's authored state, with a radius-safe nearer approach and maximum
    // legal upward pitch. This admits a partial upper/lintel enclosure view;
    // the 4.10 m rim remains beyond the production camera's vertical FOV.
    {.id = 152,
     .name = "layout-c-wall-panel-upward",
     .baseShowcaseCheckpointId = 2,
     .cameraX = 2.55f,
     .cameraZ = -9.45f,
     .yaw = 3.14159265359f,
     .pitch = 0.28f,
     .primaryArmsMayBeOutsideFrame = true},
    {.id = 153,
     .name = "waterfall-guards-entry",
     .baseShowcaseCheckpointId = 2,
     .cameraX = -3.00f,
     .cameraZ = -15.20f,
     .yaw = -1.57079632679f,
     .pitch = -0.06f,
     .stagesWaterfallGuards = true},
    {.id = 154,
     .name = "waterfall-guards-walk-early",
     .baseShowcaseCheckpointId = 2,
     .cameraX = -3.45f,
     .cameraZ = -15.20f,
     .yaw = -1.57079632679f,
     .pitch = -0.06f,
     .stagesWaterfallGuards = true,
     .waterfallGuardFixedTicks = 6u},
    {.id = 155,
     .name = "waterfall-guards-walk-later",
     .baseShowcaseCheckpointId = 2,
     .cameraX = -3.45f,
     .cameraZ = -15.20f,
     .yaw = -1.57079632679f,
     .pitch = -0.06f,
     .stagesWaterfallGuards = true,
     .waterfallGuardFixedTicks = 18u},
    {156, "dust-box-front", 0, 0.0f, -0.25f, 0.0f, 0.14f},
    {157, "dust-box-oblique", 0, 0.10f, -0.25f, 0.06f, 0.14f},
    {158, "dust-ellipsoid", 2, -3.85f, -15.20f, -1.57079632679f, 0.14f},
    {159, "dust-box-wall", 0, 0.0f, -0.25f, 0.70f, -0.08f},
    // Real shared parry at the owner-reported waterfall stance, without the
    // separate encounter/equipment seed used by the staged guard previews.
    {160, "player-torch-parry-clearance", 2, 0.495964f, -15.143019f, -1.561293f, -0.04f,
     DevelopmentCombatPose::ParryActive},
    // Ordinary legal views of the first-bend grate's floor and two returns.
    // These inspect level geometry; dedicated primary ownership still applies.
    {.id = 161, .name = "wall-panel-bottom", .baseShowcaseCheckpointId = 2,
     .cameraX = 2.575f, .cameraZ = -10.20f, .yaw = 3.14159265359f,
     .pitch = -0.32f, .primaryArmsMayBeOutsideFrame = true},
    {.id = 162, .name = "wall-panel-bottom-left", .baseShowcaseCheckpointId = 2,
     .cameraX = 1.75f, .cameraZ = -10.10f, .yaw = 2.646f,
     .pitch = -0.32f, .primaryArmsMayBeOutsideFrame = true},
    {.id = 163, .name = "wall-panel-bottom-right", .baseShowcaseCheckpointId = 2,
     .cameraX = 3.40f, .cameraZ = -10.10f, .yaw = 3.637f,
     .pitch = -0.32f, .primaryArmsMayBeOutsideFrame = true},
    // Frozen water-interface lighting inspections; no scene/equipment override.
    {.id = 180, .name = "water-torch-near", .baseShowcaseCheckpointId = 2,
     .cameraX = -1.15f, .cameraZ = -15.20f, .yaw = -1.57079632679f,
     .pitch = -0.16f, .primaryArmsMayBeOutsideFrame = true},
    {.id = 181, .name = "water-torch-far", .baseShowcaseCheckpointId = 2,
     .cameraX = 2.00f, .cameraZ = -15.20f, .yaw = -1.57079632679f,
     .pitch = -0.10f, .primaryArmsMayBeOutsideFrame = true},
    {.id = 182, .name = "water-torch-oblique", .baseShowcaseCheckpointId = 2,
     .cameraX = 0.00f, .cameraZ = -14.30f, .yaw = -1.18055f,
     .pitch = -0.20f, .primaryArmsMayBeOutsideFrame = true},
    {.id = 183, .name = "water-torch-catchment", .baseShowcaseCheckpointId = 2,
     .cameraX = -0.80f, .cameraZ = -15.85f, .yaw = -1.94055f,
     .pitch = -0.32f, .primaryArmsMayBeOutsideFrame = true},
}};

constexpr const DevelopmentCheckpoint* FindDevelopmentCheckpoint(std::string_view name)
{
    for (const DevelopmentCheckpoint& checkpoint : kDevelopmentCheckpoints)
    {
        if (checkpoint.name == name) return &checkpoint;
    }
    return nullptr;
}

constexpr const DevelopmentCheckpoint* FindDevelopmentCheckpoint(std::int32_t id)
{
    for (const DevelopmentCheckpoint& checkpoint : kDevelopmentCheckpoints)
    {
        if (checkpoint.id == id) return &checkpoint;
    }
    return nullptr;
}

} // namespace horde::gameplay
