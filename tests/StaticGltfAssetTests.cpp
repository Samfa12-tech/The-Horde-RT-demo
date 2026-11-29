#include "scene/assets/AssetManifest.h"
#include "scene/assets/AssetValidation.h"
#include "scene/assets/DielectricTopologyMath.h"
#include "scene/assets/GltfDocument.h"
#include "scene/assets/StaticMeshAsset.h"
#include "scene/assets/PlayerPrimitiveContract.h"
#include "scene/ChapterTerrainSurface.h"
#include "vulkan/raytracing/RtLanternGeometryProfile.h"
#include "vulkan/raytracing/RtStaticMeshSlot.h"
#include "cgltf/cgltf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace
{

int failures = 0;
std::filesystem::path executablePath;
const std::filesystem::path kFixtureRoot{HORDE_RT_STATIC_GLTF_FIXTURE_DIR};
const std::filesystem::path kDielectricFixtureRoot{HORDE_RT_DIELECTRIC_FIXTURE_DIR};

void Check(bool condition, std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

bool IsSafeCyclicRejectionDiagnostic(std::string_view diagnostic)
{
    return diagnostic == "Static GLB failed cgltf structural validation." ||
           diagnostic == "Static GLB contains an out-of-range accessor or index reference.";
}

std::uint64_t CurrentProcessId()
{
#if defined(_WIN32)
    return static_cast<std::uint64_t>(_getpid());
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

class ScopedStaticGltfTestDirectory
{
public:
    ScopedStaticGltfTestDirectory()
    {
        base_ = std::filesystem::absolute(
            std::filesystem::temp_directory_path()).lexically_normal();
        if (!base_.has_filename()) base_ = base_.parent_path();
#if defined(NDEBUG)
        constexpr std::string_view configuration = "release";
#else
        constexpr std::string_view configuration = "debug";
#endif
        root_ = (base_ / (std::string("horde-rt-static-gltf-tests-") +
                          std::string(configuration) + "-pid-" +
                          std::to_string(CurrentProcessId()))).lexically_normal();
        safe_ = root_.parent_path() == base_ &&
            root_.filename().string().starts_with(
                "horde-rt-static-gltf-tests-");
        if (!safe_)
        {
            std::cerr << "Unsafe temporary root rejected: base='" << base_.string()
                      << "' root='" << root_.string() << "'\n";
            return;
        }
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        error.clear();
        std::filesystem::create_directories(root_, error);
        ready_ = !error && std::filesystem::is_directory(root_);
        if (!ready_)
        {
            std::cerr << "Temporary root setup failed: base='" << base_.string()
                      << "' root='" << root_.string() << "' safe=" << safe_
                      << " error='" << error.message() << "'\n";
        }
    }

    ~ScopedStaticGltfTestDirectory()
    {
        if (!safe_) return;
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    ScopedStaticGltfTestDirectory(const ScopedStaticGltfTestDirectory&) = delete;
    ScopedStaticGltfTestDirectory& operator=(
        const ScopedStaticGltfTestDirectory&) = delete;

    [[nodiscard]] bool Ready() const { return ready_; }
    [[nodiscard]] const std::filesystem::path& Path() const { return root_; }

private:
    std::filesystem::path base_;
    std::filesystem::path root_;
    bool safe_ = false;
    bool ready_ = false;
};

std::vector<std::uint8_t> ReadBytes(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

std::uint32_t ReadU32(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1u]) << 8u) |
           (static_cast<std::uint32_t>(bytes[offset + 2u]) << 16u) |
           (static_cast<std::uint32_t>(bytes[offset + 3u]) << 24u);
}

void AppendU32(std::vector<std::uint8_t>& bytes, std::uint32_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
}

void WriteFloat(std::vector<std::uint8_t>& bytes, std::size_t offset, float value)
{
    static_assert(sizeof(float) == 4u);
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void AppendFloat(std::vector<std::uint8_t>& bytes, float value)
{
    static_assert(sizeof(float) == 4u);
    const auto offset = bytes.size();
    bytes.resize(offset + sizeof(value));
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void AppendU16(std::vector<std::uint8_t>& bytes, std::uint16_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
}

bool NearlyEqual(float actual, float expected, float epsilon = 0.00001f)
{
    return std::abs(actual - expected) <= epsilon;
}

void WriteBytes(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::string ReadText(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void WriteText(const std::filesystem::path& path, std::string_view text)
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

struct GlbParts
{
    std::string json;
    std::vector<std::uint8_t> binary;
};

GlbParts ReadGlbParts()
{
    const auto bytes = ReadBytes(kFixtureRoot / "valid-multi.glb");
    const std::uint32_t jsonLength = ReadU32(bytes, 12u);
    std::string json(bytes.begin() + 20u, bytes.begin() + 20u + jsonLength);
    while (!json.empty() && json.back() == ' ') json.pop_back();
    const std::size_t binaryHeader = 20u + jsonLength;
    const std::uint32_t binaryLength = ReadU32(bytes, binaryHeader);
    return {json, {bytes.begin() + binaryHeader + 8u,
                   bytes.begin() + binaryHeader + 8u + binaryLength}};
}

void WriteGlb(const std::filesystem::path& path, std::string json,
              std::vector<std::uint8_t> binary)
{
    while ((json.size() & 3u) != 0u) json.push_back(' ');
    while ((binary.size() & 3u) != 0u) binary.push_back(0u);
    std::vector<std::uint8_t> bytes;
    AppendU32(bytes, 0x46546c67u);
    AppendU32(bytes, 2u);
    AppendU32(bytes, static_cast<std::uint32_t>(12u + 8u + json.size() + 8u + binary.size()));
    AppendU32(bytes, static_cast<std::uint32_t>(json.size()));
    AppendU32(bytes, 0x4e4f534au);
    bytes.insert(bytes.end(), json.begin(), json.end());
    AppendU32(bytes, static_cast<std::uint32_t>(binary.size()));
    AppendU32(bytes, 0x004e4942u);
    bytes.insert(bytes.end(), binary.begin(), binary.end());
    WriteBytes(path, bytes);
}

std::filesystem::path RewriteGlb(const std::filesystem::path& root,
                                 std::string_view name,
                                 std::string_view before,
                                 std::string_view after)
{
    auto parts = ReadGlbParts();
    const auto offset = parts.json.find(before);
    Check(offset != std::string::npos, std::string("test mutation source exists for ") + std::string(name));
    if (offset != std::string::npos)
    {
        parts.json.replace(offset, before.size(), after);
    }
    const auto path = root / name;
    WriteGlb(path, std::move(parts.json), std::move(parts.binary));
    return path;
}

std::filesystem::path RewriteManifest(const std::filesystem::path& root,
                                      std::string_view name,
                                      std::string_view before,
                                      std::string_view after)
{
    std::string text = ReadText(kFixtureRoot / "valid.manifest.json");
    const auto offset = text.find(before);
    Check(offset != std::string::npos, std::string("manifest mutation source exists for ") + std::string(name));
    if (offset != std::string::npos) text.replace(offset, before.size(), after);
    const auto path = root / name;
    WriteText(path, text);
    return path;
}

std::filesystem::path WriteClosedDielectricGlb(const std::filesystem::path& root,
                                               std::string_view name,
                                               bool omitFrontFace,
                                               bool duplicateBottomTriangle,
                                               bool includeVolume = true,
                                               float thicknessFactor = 1.0f,
                                               int windingMutation = 0,
                                               std::string_view nodeTransform = {},
                                               bool tetrahedron = false,
                                               int geometryMutation = 0)
{
    std::vector<std::array<float, 3u>> positions{
        {{-0.5f, -0.5f, -0.5f}}, {{0.5f, -0.5f, -0.5f}},
        {{0.5f, 0.5f, -0.5f}}, {{-0.5f, 0.5f, -0.5f}},
        {{-0.5f, -0.5f, 0.5f}}, {{0.5f, -0.5f, 0.5f}},
        {{0.5f, 0.5f, 0.5f}}, {{-0.5f, 0.5f, 0.5f}}};
    constexpr std::array<std::uint16_t, 36u> closedIndices{{
        0, 2, 1, 0, 3, 2,
        4, 5, 6, 4, 6, 7,
        0, 4, 7, 0, 7, 3,
        1, 2, 6, 1, 6, 5,
        0, 1, 5, 0, 5, 4,
        3, 7, 6, 3, 6, 2}};
    std::vector<std::uint16_t> indices(closedIndices.begin(), closedIndices.end());
    if (geometryMutation == 1)
        for (auto& position : positions) position[0] += position[2] * 0.00001f;
    if (geometryMutation == 2) positions[7u][0] += 0.000005f;
    if (tetrahedron)
    {
        positions = {{{1.0f, 1.0f, 1.0f}}, {{2.0f, 1.0f, 1.0f}},
                     {{1.0f, 2.0f, 1.0f}}, {{1.0f, 1.0f, 2.0f}}};
        indices = {0u, 2u, 1u, 0u, 1u, 3u,
                   0u, 3u, 2u, 1u, 2u, 3u};
    }
    if (omitFrontFace) indices.erase(indices.begin() + 6, indices.begin() + 12);
    if (duplicateBottomTriangle) indices.insert(indices.end(), {0u, 1u, 5u});
    if (windingMutation == 1)
    {
        for (std::size_t triangle = 0u; triangle + 2u < indices.size(); triangle += 3u)
            std::swap(indices[triangle + 1u], indices[triangle + 2u]);
    }
    else if (windingMutation == 2 && indices.size() >= 3u)
    {
        std::swap(indices[1], indices[2]);
    }

    std::vector<std::uint8_t> binary;
    for (const auto& p : positions)
        for (float value : p) AppendFloat(binary, value);
    const std::size_t normalOffset = binary.size();
    for (const auto& p : positions)
    {
        const float length = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        AppendFloat(binary, p[0] / length);
        AppendFloat(binary, p[1] / length);
        AppendFloat(binary, p[2] / length);
    }
    const std::size_t uvOffset = binary.size();
    for (std::size_t vertex = 0u; vertex < positions.size(); ++vertex)
    {
        AppendFloat(binary, (vertex & 1u) != 0u ? 1.0f : 0.0f);
        AppendFloat(binary, (vertex & 2u) != 0u ? 1.0f : 0.0f);
    }
    const std::size_t indexOffset = binary.size();
    for (std::uint16_t index : indices) AppendU16(binary, index);

    std::array<float, 3u> positionMinimum{{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()}};
    std::array<float, 3u> positionMaximum{{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest()}};
    for (const auto& position : positions)
        for (std::size_t axis = 0u; axis < 3u; ++axis)
        {
            positionMinimum[axis] = std::min(positionMinimum[axis], position[axis]);
            positionMaximum[axis] = std::max(positionMaximum[axis], position[axis]);
        }
    const auto jsonVector = [](const std::array<float, 3u>& value) {
        return "[" + std::to_string(value[0]) + "," +
            std::to_string(value[1]) + "," + std::to_string(value[2]) + "]";
    };

    const std::string extensionNames = includeVolume
        ? "[\"KHR_materials_transmission\",\"KHR_materials_volume\",\"KHR_materials_ior\"]"
        : "[\"KHR_materials_transmission\",\"KHR_materials_ior\"]";
    const std::string volumeExtension = includeVolume
        ? ",\"KHR_materials_volume\":{\"thicknessFactor\":" +
              std::to_string(thicknessFactor) +
              ",\"attenuationDistance\":2,\"attenuationColor\":[0.75,0.9,1]}"
        : "";
    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"extensionsUsed\":" + extensionNames + ","
        "\"extensionsRequired\":" + extensionNames + ","
        "\"buffers\":[{\"byteLength\":" + std::to_string(binary.size()) + "}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":" +
            std::to_string(positions.size() * 3u * sizeof(float)) + ",\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(normalOffset) +
            ",\"byteLength\":" +
            std::to_string(positions.size() * 3u * sizeof(float)) + ",\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(uvOffset) +
            ",\"byteLength\":" +
            std::to_string(positions.size() * 2u * sizeof(float)) + ",\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(indexOffset) +
            ",\"byteLength\":" + std::to_string(indices.size() * 2u) +
            ",\"target\":34963}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":" +
            std::to_string(positions.size()) + ",\"type\":\"VEC3\",\"min\":" +
            jsonVector(positionMinimum) + ",\"max\":" + jsonVector(positionMaximum) + "},"
        "{\"bufferView\":1,\"componentType\":5126,\"count\":" +
            std::to_string(positions.size()) + ",\"type\":\"VEC3\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":" +
            std::to_string(positions.size()) + ",\"type\":\"VEC2\"},"
        "{\"bufferView\":3,\"componentType\":5123,\"count\":" +
            std::to_string(indices.size()) + ",\"type\":\"SCALAR\"}],"
        "\"materials\":[{\"name\":\"ClosedGlass\",\"doubleSided\":true,"
        "\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.92,0.97,1,1],\"metallicFactor\":0,\"roughnessFactor\":0.12},"
        "\"extensions\":{\"KHR_materials_transmission\":{\"transmissionFactor\":0.94},"
        "\"KHR_materials_ior\":{\"ior\":1.52}" + volumeExtension + "}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},"
        "\"indices\":3,\"material\":0,\"mode\":4}]}],"
        "\"nodes\":[{\"name\":\"Root\",\"mesh\":0" +
            std::string(nodeTransform) +
            "},{\"name\":\"grip\"}],\"scenes\":[{\"nodes\":[0,1]}],\"scene\":0}";
    const auto path = root / name;
    WriteGlb(path, json, std::move(binary));
    return path;
}

void TestTransmissionDefaultThinWallSemantics(
    const std::filesystem::path& temporaryRoot,
    const horde::scene::assets::AssetManifest& sourceManifest)
{
    auto manifest = sourceManifest;
    manifest.materialOverrides.clear();
    manifest.budgets.maxIndices = 48u;
    manifest.lods[0].maxTriangles = 16u;
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;

    const auto extensionOnly = WriteClosedDielectricGlb(
        temporaryRoot, "transmission-only-lod0.runtime.glb", false, false, false);
    Check(horde::scene::assets::StaticMeshAsset::Load(
              extensionOnly, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 512u) != 0u,
          std::string("transmission without KHR_volume maps to ThinWall: ") + diagnostic);

    const auto zeroThickness = WriteClosedDielectricGlb(
        temporaryRoot, "zero-thickness-lod0.runtime.glb", false, false, true, 0.0f);
    Check(horde::scene::assets::StaticMeshAsset::Load(
              zeroThickness, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 512u) != 0u,
          std::string("KHR_volume zero thickness maps to ThinWall: ") + diagnostic);

    horde::scene::assets::MaterialOverride explicitFalse;
    explicitFalse.material = "ClosedGlass";
    explicitFalse.hasThinWall = true;
    explicitFalse.thinWall = false;
    manifest.materialOverrides = {explicitFalse};
    Check(horde::scene::assets::StaticMeshAsset::Load(
              zeroThickness, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 512u) != 0u,
          "zero-thickness glTF semantics remain ThinWall despite a contradictory false override");

    horde::scene::assets::MaterialOverride thickOverride;
    thickOverride.material = "ClosedGlass";
    thickOverride.hasThicknessFactor = true;
    thickOverride.thicknessFactor = 0.004f;
    manifest.materialOverrides = {thickOverride};
    Check(horde::scene::assets::StaticMeshAsset::Load(
              extensionOnly, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 512u) == 0u &&
              NearlyEqual(asset.materials[0].thicknessFactor, 0.004f),
          std::string("audited positive thickness override selects real closed-volume intent: ") + diagnostic);
}

void ExpectManifestFailure(const std::filesystem::path& path, std::string_view expected)
{
    horde::scene::assets::AssetManifest manifest;
    std::string diagnostic;
    Check(!horde::scene::assets::AssetManifest::Load(path, manifest, diagnostic),
          std::string("manifest must fail: ") + path.filename().string());
    Check(diagnostic == expected,
          std::string("manifest diagnostic for ") + path.filename().string() +
              " expected '" + std::string(expected) + "' got '" + diagnostic + "'");
}

void ExpectAssetFailure(const std::filesystem::path& path,
                        const horde::scene::assets::AssetManifest& manifest,
                        std::string_view expected)
{
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;
    Check(!horde::scene::assets::StaticMeshAsset::Load(path, manifest, asset, diagnostic),
          std::string("asset must fail: ") + path.filename().string());
    Check(diagnostic == expected,
          std::string("asset diagnostic for ") + path.filename().string() +
              " expected '" + std::string(expected) + "' got '" + diagnostic + "'");
}

void ExpectAssetFailureContains(
    const std::filesystem::path& path,
    const horde::scene::assets::AssetManifest& manifest,
    std::initializer_list<std::string_view> expectedFragments)
{
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;
    Check(!horde::scene::assets::StaticMeshAsset::Load(path, manifest, asset, diagnostic),
          std::string("asset must fail: ") + path.filename().string());
    for (const std::string_view fragment : expectedFragments)
    {
        Check(diagnostic.find(fragment) != std::string::npos,
              std::string("asset diagnostic for ") + path.filename().string() +
                  " must contain '" + std::string(fragment) + "', got '" + diagnostic + "'");
    }
}

void TestManifestContract(const std::filesystem::path& temporaryRoot)
{
    using horde::scene::assets::AssetManifest;
    AssetManifest manifest;
    std::string diagnostic;
    Check(AssetManifest::Load(kFixtureRoot / "valid.manifest.json", manifest, diagnostic),
          std::string("valid manifest loads: ") + diagnostic);
    Check(manifest.schema == 1u, "schema 1 is retained");
    Check(manifest.assetName == "fixture-static-mesh", "asset name is retained");
    Check(manifest.metresPerUnit == 1.0f, "metre scale is retained");
    Check(manifest.upAxis == "+Y" && manifest.forwardAxis == "+Z", "coordinate contract is retained");
    Check(manifest.budgets.maxVertices == 16u && manifest.budgets.maxIndices == 24u,
          "geometry budgets are retained");
    Check(manifest.lods.size() == 1u && manifest.lods[0].name == "lod0" &&
              manifest.lods[0].maxTriangles == 8u,
          "LOD contract is retained");
    Check(manifest.requiredSockets.size() == 1u && manifest.requiredSockets[0] == "grip",
          "socket contract is retained");
    Check(manifest.textureProfile.androidEncoding == "astc" &&
              manifest.textureProfile.windowsEncoding == "rgba8" && manifest.textureProfile.mipmapped,
          "runtime texture profile is retained");
    Check(manifest.materialOverrides.size() == 1u &&
              manifest.materialOverrides[0].material == "FixtureMaterial" &&
              manifest.materialOverrides[0].emissiveStrength == 2.0f &&
              manifest.materialOverrides[0].transmissionFactor == 0.73f &&
              manifest.materialOverrides[0].ior == 1.61f &&
              manifest.materialOverrides[0].thicknessFactor == 0.42f &&
              manifest.materialOverrides[0].attenuationDistance == 2.5f &&
              manifest.materialOverrides[0].attenuationColor ==
                  std::array<float, 3u>{{0.8f, 0.9f, 1.0f}} &&
              manifest.materialOverrides[0].roughnessFactor == 0.18f &&
              manifest.materialOverrides[0].thinWall,
          "dielectric material overrides are retained");

    ExpectManifestFailure(kFixtureRoot / "bad-schema.manifest.json",
                          "Asset manifest schema must be 1.");
    ExpectManifestFailure(kFixtureRoot / "bad-scale.manifest.json",
                          "Asset manifest metresPerUnit must be finite and greater than zero.");
    ExpectManifestFailure(kFixtureRoot / "bad-axis.manifest.json",
                          "Asset manifest coordinateSystem must be +Y up and +Z forward.");
    ExpectManifestFailure(
        RewriteManifest(temporaryRoot, "bad-budget.manifest.json", "\"maxVertices\": 16", "\"maxVertices\": 0"),
        "Asset manifest budgets must all be greater than zero.");
    ExpectManifestFailure(
        RewriteManifest(temporaryRoot, "zero-lod.manifest.json", "\"maxTriangles\": 8", "\"maxTriangles\": 0"),
        "Asset manifest LOD 'lod0' maxTriangles must be greater than zero.");
    ExpectManifestFailure(
        RewriteManifest(temporaryRoot, "bad-profile.manifest.json", "\"android\": \"astc\"", "\"android\": \"rgba8\""),
        "Asset manifest runtimeTextureProfile must be Android ASTC, Windows RGBA8, and mipmapped.");

    ExpectManifestFailure(
        RewriteManifest(temporaryRoot, "duplicate-root-key.manifest.json",
                        "\"schema\": 1,", "\"schema\": 1, \"schema\": 1,"),
        "Asset manifest JSON contains duplicate key 'schema'.");

    const auto trailingGarbage = temporaryRoot / "trailing-garbage.manifest.json";
    WriteText(trailingGarbage, ReadText(kFixtureRoot / "valid.manifest.json") + " trailing");
    ExpectManifestFailure(trailingGarbage,
                          "Asset manifest JSON has trailing content.");

    ExpectManifestFailure(
        RewriteManifest(temporaryRoot, "wrong-nesting.manifest.json",
                        "\"schema\": 1,", "\"metadata\": {\"schema\": 1},"),
        "Asset manifest contains unsupported root field 'metadata'.");

    const auto oversizedManifest = temporaryRoot / "oversized.manifest.json";
    {
        std::ofstream output(oversizedManifest, std::ios::binary | std::ios::trunc);
        output.seekp(static_cast<std::streamoff>(1024u * 1024u));
        output.put('x');
    }
    ExpectManifestFailure(oversizedManifest,
                          "Asset manifest exceeds the bounded JSON size limit.");
}

void TestPlayerSemanticManifestAndGeometry(const std::filesystem::path& temporaryRoot)
{
    using namespace horde::scene::assets;
    AssetManifest manifest;
    std::string diagnostic;
    Check(AssetManifest::Load(kFixtureRoot / "valid.manifest.json", manifest, diagnostic),
          "generic asset remains compatible without player semantics");
    Check(!manifest.ValidatePlayerSemantics(diagnostic), "player consumer rejects an undeclared contract");

    const std::array<std::string, 4> declarations{{
        R"({"material":"BodyPrimaryVisible","firstPersonPrimary":true,"shadow":true,"reflection":true})",
        R"({"material":"HeadPrimaryMasked","firstPersonPrimary":false,"shadow":true,"reflection":true})",
        R"({"material":"NearFacePrimaryMasked","firstPersonPrimary":false,"shadow":true,"reflection":true})",
        R"({"material":"GauntletPrimaryVisible","firstPersonPrimary":true,"shadow":true,"reflection":true})",
    }};
    const std::string bodyRemainderDeclaration =
        R"({"material":"BodyRemainderPrimaryVisible","firstPersonPrimary":true,"shadow":true,"reflection":true})";
    const auto writeManifest = [&](const std::vector<std::string>& entries,
                                   std::string_view role = {}) {
        std::string field;
        if (!role.empty()) field = "\"playerAssetRole\":\"" + std::string(role) + "\",";
        field += "\"primitiveSemantics\":[";
        for (std::size_t i = 0; i < entries.size(); ++i) field += (i ? "," : "") + entries[i];
        field += "],\"schema\": 1,";
        return RewriteManifest(temporaryRoot, "player.manifest.json", "\"schema\": 1,", field);
    };
    std::array<unsigned, 4> order{{0, 1, 2, 3}};
    do {
        std::vector<std::string> entries;
        for (const auto index : order) entries.push_back(declarations[index]);
        Check(AssetManifest::Load(writeManifest(entries), manifest, diagnostic) &&
                  manifest.ValidatePlayerSemantics(diagnostic), "manifest order must not determine semantics");
        auto copied = manifest;
        manifest = {};
        Check(copied.ValidatePlayerSemantics(diagnostic), "copied parsed manifest owns its material strings");
    } while (std::next_permutation(order.begin(), order.end()));
    std::vector<std::string> extendedDeclarations(declarations.begin(), declarations.end());
    extendedDeclarations.push_back(bodyRemainderDeclaration);
    Check(AssetManifest::Load(writeManifest(extendedDeclarations, "WorldBody"), manifest, diagnostic) &&
              manifest.playerAssetRole == PlayerAssetRole::WorldBody &&
              manifest.ValidatePlayerSemantics(diagnostic),
          "explicit WorldBody role accepts the exact five-part profile");
    Check(AssetManifest::Load(writeManifest({declarations.begin(), declarations.end()}), manifest, diagnostic) &&
              manifest.playerAssetRole == PlayerAssetRole::Unspecified &&
              manifest.ValidatePlayerSemantics(diagnostic),
          "legacy four-part manifest remains compatible without an explicit role");
    const auto rejected = [&](std::vector<std::string> entries, const char* message) {
        Check(!AssetManifest::Load(writeManifest(entries), manifest, diagnostic) && !diagnostic.empty(), message);
    };
    rejected({}, "explicit empty semantics rejected");
    rejected({declarations[0], declarations[1], declarations[2]}, "stale three-way manifest rejected");
    rejected({declarations[0], declarations[1], declarations[2], declarations[0]}, "duplicate semantic rejected");
    rejected({declarations[0], declarations[1], declarations[2], declarations[3], declarations[3]}, "extra semantic rejected");
    rejected({declarations[0], declarations[1], declarations[2], bodyRemainderDeclaration},
             "five-part profile cannot replace a legacy semantic");
    rejected({declarations[0], declarations[1], declarations[2], declarations[3], declarations[3]},
             "five-part profile rejects duplicate names");
    auto extendedWithUnknown = extendedDeclarations;
    extendedWithUnknown.back() = R"({"material":"Unknown","firstPersonPrimary":true,"shadow":true,"reflection":true})";
    Check(!AssetManifest::Load(writeManifest(extendedWithUnknown, "WorldBody"), manifest, diagnostic) &&
              !diagnostic.empty(),
          "five-part profile rejects unknown semantics");
    Check(!AssetManifest::Load(writeManifest(extendedDeclarations), manifest, diagnostic) &&
              !diagnostic.empty(),
          "five-part profile requires explicit WorldBody role");
    const auto mutateLast = [&](std::string_view before, std::string_view after, const char* message) {
        std::vector<std::string> entries(declarations.begin(), declarations.end());
        const auto offset = entries.back().find(before);
        Check(offset != std::string::npos, "semantic mutation source exists");
        if (offset != std::string::npos) entries.back().replace(offset, before.size(), after);
        rejected(entries, message);
    };
    mutateLast("GauntletPrimaryVisible", "Unknown", "unknown manifest semantic rejected");
    mutateLast("\"firstPersonPrimary\":true", "\"firstPersonPrimary\":false", "visibility conflict rejected");
    mutateLast("\"reflection\":true", "\"reflection\":1", "nonboolean visibility rejected");
    mutateLast(",\"reflection\":true", "", "missing visibility field rejected");
    mutateLast("\"shadow\":true", "\"shadow\":true,\"shadow\":true", "duplicate visibility field rejected");
    mutateLast("\"shadow\":true", "\"shadow\":true,\"unexpected\":true", "unknown semantic field rejected");
    Check(AssetManifest::Load(writeManifest({declarations.begin(), declarations.end()}), manifest, diagnostic),
          "four-way manifest restored for geometry tests");
    manifest.materialOverrides.clear();

    // A small real GLB fixture: four primitives share triangle accessors but have
    // distinct named materials. Reorder geometry independently of declarations.
    std::vector<std::uint8_t> binary;
    for (const float value : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f}) AppendFloat(binary, value);
    for (unsigned i = 0; i < 3; ++i)
        for (const float value : {0.f, 0.f, 1.f}) AppendFloat(binary, value);
    for (const float value : {0.f, 0.f, 1.f, 0.f, 0.f, 1.f}) AppendFloat(binary, value);
    for (std::uint16_t i = 0; i < 3; ++i) AppendU16(binary, i);
    const auto writeGeometry = [&](const std::vector<unsigned>& primitiveOrder,
                                   bool unknownName = false,
                                   bool extendedProfile = false) {
        std::string json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":102}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":24},{"buffer":0,"byteOffset":96,"byteLength":6}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}],"materials":[)";
        const std::size_t materialCount = extendedProfile
            ? kPlayerPrimitiveContract.size() : kLegacyPlayerPrimitiveCount;
        for (std::size_t i = 0; i < materialCount; ++i) {
            if (i) json += ',';
            json += "{\"name\":\"" + std::string(unknownName && i == 3 ? "Unknown" : kPlayerPrimitiveContract[i].material) + "\"}";
        }
        json += "],\"meshes\":[{\"primitives\":[";
        for (std::size_t i = 0; i < primitiveOrder.size(); ++i) {
            if (i) json += ',';
            json += R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"indices":3,"material":)" +
                std::to_string(primitiveOrder[i]) + "}";
        }
        json += R"(]}],"nodes":[{"name":"grip","mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
        const auto path = temporaryRoot / "player-semantics.glb";
        WriteGlb(path, json, binary);
        return path;
    };
    StaticMeshAsset asset;
    do {
        const auto path = writeGeometry({order.begin(), order.end()});
        const bool loaded = StaticMeshAsset::Load(path, manifest, asset, diagnostic);
        Check(loaded, std::string("four-way reordered geometry loads: ") + diagnostic);
        if (loaded) for (const auto& material : asset.materials) {
            const auto* contract = FindPlayerPrimitiveContract(material.name);
            const std::uint32_t expected = contract->semantic == PlayerPrimitiveSemantic::Head ? 128u :
                contract->semantic == PlayerPrimitiveSemantic::NearFace ? 256u : 0u;
            Check((material.flags & (128u | 256u)) == expected, "name-based primary masks survive geometry reordering");
        }
    } while (std::next_permutation(order.begin(), order.end()));
    Check(AssetManifest::Load(writeManifest(extendedDeclarations, "WorldBody"), manifest, diagnostic),
          "extended manifest reloads for geometry validation");
    if (manifest.playerAssetRole == PlayerAssetRole::WorldBody)
    {
        const auto extendedPath = writeGeometry({0u, 1u, 2u, 3u, 4u}, false, true);
        Check(!StaticMeshAsset::Load(extendedPath, manifest, asset, diagnostic),
              "extended semantics must not bypass the legacy four-primitive budget");
        manifest.budgets.maxPrimitives = 5u;
        manifest.budgets.maxMaterials = 5u;
        const bool loaded = StaticMeshAsset::Load(
            extendedPath, manifest, asset, diagnostic);
        Check(loaded, std::string("five-part body geometry loads: ") + diagnostic);
        if (loaded)
        {
            constexpr std::uint32_t kBodyRemainderPrimaryVisible = 2048u;
            for (const auto& material : asset.materials)
            {
                const auto* contract = FindPlayerPrimitiveContract(material.name);
                Check(contract != nullptr &&
                          material.textureGroup == static_cast<std::int32_t>(contract->textureGroup),
                      "five-part materials retain their named Body or Gauntlet atlas group");
                const bool isRemainder = material.name == "BodyRemainderPrimaryVisible";
                Check(((material.flags & kBodyRemainderPrimaryVisible) != 0u) == isRemainder,
                      "only BodyRemainderPrimaryVisible receives its dedicated material flag");
            }
        }
    }
    Check(AssetManifest::Load(writeManifest({declarations.begin(), declarations.end()}), manifest, diagnostic),
          "legacy manifest restored after extended geometry validation");
    for (const auto& bad : {std::vector<unsigned>{0, 1, 2}, std::vector<unsigned>{0, 1, 2, 0}}) {
        Check(!StaticMeshAsset::Load(writeGeometry(bad), manifest, asset, diagnostic) && asset.primitives.empty(),
              "missing/duplicate geometry rejected without retaining presentable asset");
    }
    Check(!StaticMeshAsset::Load(writeGeometry({0, 1, 2, 3}, true), manifest, asset, diagnostic),
          "unknown actual geometry semantic rejected");
    manifest.primitiveSemantics[0].shadow = false;
    Check(!StaticMeshAsset::Load(writeGeometry({0, 1, 2, 3}), manifest, asset, diagnostic),
          "programmatically conflicting manifest cannot bypass loader enforcement");

    const std::array<std::string, 2> viewmodelDeclarations{{
        R"({"material":"ViewmodelSleeves","firstPersonPrimary":true,"shadow":false,"reflection":false})",
        R"({"material":"ViewmodelGauntlets","firstPersonPrimary":true,"shadow":false,"reflection":false})",
    }};
    AssetManifest directViewmodel;
    directViewmodel.playerAssetRole = PlayerAssetRole::Viewmodel;
    directViewmodel.primitiveSemantics = {
        {"ViewmodelSleeves", true, false, false},
        {"ViewmodelGauntlets", true, false, false},
    };
    Check(directViewmodel.ValidatePlayerViewmodelSemantics(diagnostic),
          "direct viewmodel validator accepts only its explicit role");
    directViewmodel.playerAssetRole = PlayerAssetRole::Unspecified;
    Check(!directViewmodel.ValidatePlayerViewmodelSemantics(diagnostic),
          "direct viewmodel validator rejects a missing role");
    directViewmodel.playerAssetRole = PlayerAssetRole::WorldBody;
    Check(!directViewmodel.ValidatePlayerViewmodelSemantics(diagnostic),
          "direct viewmodel validator rejects the world-body role");
    directViewmodel.playerAssetRole = static_cast<PlayerAssetRole>(255u);
    Check(!directViewmodel.ValidatePlayerViewmodelSemantics(diagnostic),
          "direct viewmodel validator rejects an invalid role");

    AssetManifest directWorld;
    directWorld.primitiveSemantics = {
        {"BodyPrimaryVisible", true, true, true},
        {"HeadPrimaryMasked", false, true, true},
        {"NearFacePrimaryMasked", false, true, true},
        {"GauntletPrimaryVisible", true, true, true},
    };
    directWorld.playerAssetRole = PlayerAssetRole::Unspecified;
    Check(directWorld.ValidatePlayerSemantics(diagnostic),
          "direct world validator accepts legacy unspecified role");
    directWorld.playerAssetRole = PlayerAssetRole::WorldBody;
    Check(directWorld.ValidatePlayerSemantics(diagnostic),
          "direct world validator accepts explicit world-body role");
    directWorld.playerAssetRole = PlayerAssetRole::Viewmodel;
    Check(!directWorld.ValidatePlayerSemantics(diagnostic),
          "direct world validator rejects the viewmodel role");
    directWorld.playerAssetRole = static_cast<PlayerAssetRole>(255u);
    Check(!directWorld.ValidatePlayerSemantics(diagnostic),
          "direct world validator rejects an invalid role");
    directWorld.playerAssetRole = PlayerAssetRole::Unspecified;
    directWorld.primitiveSemantics.push_back(
        {"BodyRemainderPrimaryVisible", true, true, true});
    Check(!directWorld.ValidatePlayerSemantics(diagnostic),
          "direct validator rejects five-part semantics without explicit WorldBody role");
    directWorld.playerAssetRole = PlayerAssetRole::WorldBody;
    Check(directWorld.ValidatePlayerSemantics(diagnostic),
          "direct validator accepts exact five-part semantics with explicit WorldBody role");
    const auto writeViewmodelManifest = [&](const std::vector<std::string>& entries,
                                            std::string_view role = "Viewmodel") {
        std::string field = "\"playerAssetRole\":\"" + std::string(role) +
            "\",\"primitiveSemantics\":[";
        for (std::size_t i = 0u; i < entries.size(); ++i)
            field += (i ? "," : "") + entries[i];
        field += "],\"schema\": 1,";
        return RewriteManifest(temporaryRoot, "viewmodel.manifest.json",
                               "\"schema\": 1,", field);
    };
    const auto writeViewmodelGeometry = [&](const std::vector<unsigned>& primitiveOrder,
                                            bool unknownName = false) {
        std::string json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":102}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":24},{"buffer":0,"byteOffset":96,"byteLength":6}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}],"materials":[)";
        for (std::size_t i = 0u; i < kPlayerViewmodelPrimitiveContract.size(); ++i)
        {
            if (i) json += ',';
            json += "{\"name\":\"" + std::string(
                unknownName && i == 1u ? "UnknownViewmodelPart" :
                    kPlayerViewmodelPrimitiveContract[i].material) + "\"}";
        }
        json += "] ,\"meshes\":[{\"primitives\":[";
        for (std::size_t i = 0u; i < primitiveOrder.size(); ++i)
        {
            if (i) json += ',';
            json += R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"indices":3,"material":)" +
                std::to_string(primitiveOrder[i]) + "}";
        }
        json += R"(]}],"nodes":[{"name":"grip","mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
        const auto path = temporaryRoot / "viewmodel-semantics.glb";
        WriteGlb(path, json, binary);
        return path;
    };
    AssetManifest viewmodelManifest;
    Check(AssetManifest::Load(
              writeViewmodelManifest({viewmodelDeclarations.begin(), viewmodelDeclarations.end()}),
              viewmodelManifest, diagnostic) &&
              viewmodelManifest.playerAssetRole == PlayerAssetRole::Viewmodel &&
              viewmodelManifest.ValidatePlayerViewmodelSemantics(diagnostic),
          "explicit viewmodel role and declarations load");
    for (const auto order : {std::vector<unsigned>{0u, 1u}, std::vector<unsigned>{1u, 0u}})
    {
        Check(StaticMeshAsset::Load(writeViewmodelGeometry(order), viewmodelManifest,
                                    asset, diagnostic),
              std::string("both viewmodel primitive orders load: ") + diagnostic);
        if (asset.materials.size() == 2u)
        {
            for (const auto& material : asset.materials)
            {
                const auto* contract = FindPlayerViewmodelPrimitiveContract(material.name);
                Check(contract != nullptr &&
                          material.textureGroup == static_cast<std::int32_t>(contract->textureGroup),
                      "viewmodel materials receive their named body/gauntlet texture groups");
            }
        }
    }
    Check(!AssetManifest::Load(writeViewmodelManifest({}, "Viewmodel"), viewmodelManifest, diagnostic),
          "explicit viewmodel role requires declarations");
    Check(!AssetManifest::Load(writeViewmodelManifest(
                                   {viewmodelDeclarations[0], viewmodelDeclarations[0]}),
                               viewmodelManifest, diagnostic),
          "duplicate viewmodel declarations are rejected by the parser");
    auto contaminated = std::vector<std::string>{viewmodelDeclarations[0], viewmodelDeclarations[1]};
    contaminated[1] = R"({"material":"BodyPrimaryVisible","firstPersonPrimary":true,"shadow":true,"reflection":true})";
    Check(!AssetManifest::Load(writeViewmodelManifest(contaminated), viewmodelManifest, diagnostic),
          "world-body declaration cannot contaminate a viewmodel role");
    auto conflicting = std::vector<std::string>{viewmodelDeclarations[0], viewmodelDeclarations[1]};
    conflicting[0] = R"({"material":"ViewmodelSleeves","firstPersonPrimary":true,"shadow":true,"reflection":false})";
    Check(!AssetManifest::Load(writeViewmodelManifest(conflicting), viewmodelManifest, diagnostic),
          "viewmodel visibility conflicts are rejected by the parser");
    Check(!AssetManifest::Load(writeViewmodelManifest(
                                   {viewmodelDeclarations.begin(), viewmodelDeclarations.end()}, "WorldBody"),
                               viewmodelManifest, diagnostic),
          "world-body role rejects viewmodel declarations");
    Check(AssetManifest::Load(
              writeViewmodelManifest({viewmodelDeclarations.begin(), viewmodelDeclarations.end()}),
              viewmodelManifest, diagnostic),
          "viewmodel manifest is restored for geometry validation");
    Check(!StaticMeshAsset::Load(writeViewmodelGeometry({0u}), viewmodelManifest,
                                 asset, diagnostic),
          "missing actual viewmodel primitive is rejected");
    Check(!StaticMeshAsset::Load(writeViewmodelGeometry({0u, 0u}), viewmodelManifest,
                                 asset, diagnostic),
          "duplicate actual viewmodel primitive is rejected");
    Check(!StaticMeshAsset::Load(writeViewmodelGeometry({0u, 1u}, true), viewmodelManifest,
                                 asset, diagnostic),
          "unknown actual viewmodel primitive is rejected");
}

void TestSharedTextureSourceRouting()
{
    using horde::scene::assets::StaticMaterial;
    using horde::scene::assets::StaticMeshAsset;
    using horde::vulkan::raytracing::RtStaticMeshSlot;
    using horde::vulkan::raytracing::StaticRtAssetRegistration;

    const auto makeMaterial = [](std::string name, std::int32_t group,
                                 std::int32_t seed,
                                 std::array<bool, 4u> presence = {{true, true, true, true}},
                                 float factor = 1.0f) {
        StaticMaterial material;
        material.name = std::move(name);
        material.textureGroup = group;
        material.baseColorFactor = {{factor, 0.5f, 0.25f, 1.0f}};
        material.baseColorTexture = presence[0] ? seed : -1;
        material.normalTexture = presence[1] ? seed + 10 : -1;
        material.ormTexture = presence[2] ? seed + 20 : -1;
        material.emissiveTexture = presence[3] ? seed + 30 : -1;
        return material;
    };
    const auto makeAsset = [](std::vector<StaticMaterial> materials) {
        StaticMeshAsset asset;
        asset.materials = std::move(materials);
        asset.nodeTransforms.resize(1u);
        asset.vertices.resize(asset.materials.size() * 3u);
        asset.indices.resize(asset.materials.size() * 3u);
        for (std::size_t i = 0u; i < asset.materials.size(); ++i)
        {
            asset.indices[i * 3u + 0u] = 0u;
            asset.indices[i * 3u + 1u] = 1u;
            asset.indices[i * 3u + 2u] = 2u;
            asset.primitives.push_back({static_cast<std::uint32_t>(i * 3u),
                                        static_cast<std::uint32_t>(i * 3u), 3u,
                                        static_cast<std::uint32_t>(i), 0u});
        }
        return asset;
    };

    auto world = makeAsset({
        makeMaterial("WorldBody", 7, 1, {{true, true, true, true}}, 1.0f),
        makeMaterial("WorldGauntlet", 9, 2, {{true, true, true, true}}, 1.1f)});
    auto viewmodel = makeAsset({
        makeMaterial("ViewmodelSleeves", 7, 101, {{true, true, true, true}}, 2.0f),
        makeMaterial("ViewmodelGauntlets", 9, 102, {{true, true, true, true}}, 2.1f)});
    viewmodel.materials[0].normalScale = -0.5f;
    viewmodel.materials[0].textureScale = {{2.0f, 0.5f}};
    const StaticRtAssetRegistration worldRegistration{
        0u, 1u, 0u, 0u, &world};
    const StaticRtAssetRegistration viewmodelDefaultRegistration{
        1u, 2u, 0u, 0u, &viewmodel};
    const StaticRtAssetRegistration viewmodelAliasRegistration{
        1u, 2u, 0u, 0u, &viewmodel, &world};

    std::string diagnostic;
    RtStaticMeshSlot defaultSlot;
    Check(defaultSlot.Initialize(
              std::array<StaticRtAssetRegistration, 2u>{{
                  worldRegistration, viewmodelDefaultRegistration}}, diagnostic),
          std::string("default per-asset texture routing remains valid: ") + diagnostic);
    const auto defaultCounts = defaultSlot.TextureArrayCounts();
    Check(defaultCounts.baseColor == 4u && defaultCounts.normal == 4u &&
              defaultCounts.orm == 4u && defaultCounts.emissive == 4u,
          "default registrations retain independent per-asset texture layers");
    Check(defaultSlot.Materials().size() == 4u &&
              defaultSlot.Materials()[2u].textureLayers != defaultSlot.Materials()[0u].textureLayers &&
              defaultSlot.Vertices().size() == world.vertices.size() + viewmodel.vertices.size(),
          "default routing preserves consumer geometry and does not alias layers");

    RtStaticMeshSlot aliasedSlot;
    Check(aliasedSlot.Initialize(
              std::array<StaticRtAssetRegistration, 2u>{{
                  worldRegistration, viewmodelAliasRegistration}}, diagnostic),
          std::string("explicit texture source routing is valid: ") + diagnostic);
    const auto aliasedCounts = aliasedSlot.TextureArrayCounts();
    Check(aliasedCounts.baseColor == 2u && aliasedCounts.normal == 2u &&
              aliasedCounts.orm == 2u && aliasedCounts.emissive == 2u,
          "aliased named groups preserve provider layer counts without allocation");
    Check(aliasedSlot.Materials().size() == 4u &&
              aliasedSlot.Materials()[2u].textureLayers == aliasedSlot.Materials()[0u].textureLayers &&
              aliasedSlot.Materials()[3u].textureLayers == aliasedSlot.Materials()[1u].textureLayers &&
              aliasedSlot.Materials()[2u].baseColorFactor != aliasedSlot.Materials()[0u].baseColorFactor &&
              aliasedSlot.Vertices().size() == world.vertices.size() + viewmodel.vertices.size() &&
              aliasedSlot.InstanceMetadata()[1u].primitiveBase == world.primitives.size(),
          "aliased consumer retains independent material factors and geometry metadata");
    Check(aliasedSlot.Materials()[2u].normalScaleUvScaleBlend ==
              std::array<float, 4u>{{-0.5f, 2.0f, 0.5f, 1.0f}} &&
          aliasedSlot.Materials()[0u].normalScaleUvScaleBlend ==
              std::array<float, 4u>{{1.0f, 1.0f, 1.0f, 1.0f}},
          "world/viewmodel texture aliasing preserves independently authored normal/UV factors");

    const auto expectFailure = [&](std::vector<StaticRtAssetRegistration> registrations,
                                   std::string_view fragment, std::string_view label) {
        RtStaticMeshSlot slot;
        diagnostic.clear();
        const bool loaded = slot.Initialize(registrations, diagnostic);
    Check(!loaded && diagnostic.find(fragment) != std::string::npos,
              std::string(label) + ": " + diagnostic);
    };

    using horde::vulkan::raytracing::RtInstanceFlag;
    using horde::vulkan::raytracing::StaticRtMaterialAlias;
    constexpr auto opaque = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    auto mixedAsset = viewmodel;
    mixedAsset.materials[0] = world.materials[0];
    mixedAsset.materials[0].name = "Borrowed wood";
    const std::array oneMaterial{StaticRtMaterialAlias{0u, &world, 0u}};
    auto provider = worldRegistration;
    provider.flags = opaque;
    StaticRtAssetRegistration consumer{1u,2u,opaque,0u,&mixedAsset};
    consumer.immutableMaterialAliases = oneMaterial;
    auto partialProvider = provider;
    partialProvider.primitiveCount = 1;
    RtStaticMeshSlot mixed;
    for (const bool compact : {false, true}) {
        const std::array registrations{compact ? partialProvider : provider, consumer};
        const bool loaded = compact ? mixed.InitializeSelectedGeometry(registrations, diagnostic)
                                    : mixed.Initialize(registrations, diagnostic);
        Check(loaded, std::string("one immutable row can come from a full or compacted provider: ") + diagnostic);
        if (!loaded || mixed.Materials().size() != 3u) {
            Check(false, "one of the four input rows reuses its provider at admission");
            continue;
        }
        const auto counts = mixed.TextureArrayCounts();
        const auto& prims = mixed.PrimitiveMetadata();
        const auto table = mixed.InstanceMetadata()[consumer.instanceCustomIndex].primitiveBase;
        const auto source = mixed.InstanceMetadata()[provider.instanceCustomIndex].primitiveBase;
        Check(counts.baseColor == 3u && counts.normal == 3u && counts.orm == 3u && counts.emissive == 3u &&
              prims[table].materialIndex == prims[source].materialIndex &&
              prims[table+1].materialIndex != prims[table].materialIndex,
              "only the bound material reuses the donor row and its maps");
    }
    {
        auto fabric=makeAsset({StaticMaterial{}});
        auto awning=fabric;
        const std::array binding{StaticRtMaterialAlias{0u,&fabric,0u}};
        StaticRtAssetRegistration original{0u,1u,opaque,0u,&fabric};
        StaticRtAssetRegistration copy{1u,2u,opaque,0u,&awning};
        copy.immutableMaterialAliases=binding;
        RtStaticMeshSlot cloth;
        const std::array pair{original,copy};
        Check(cloth.InitializeSelectedGeometry(pair,diagnostic) && cloth.Materials().size()==1u &&
              cloth.TextureArrayCounts().baseColor==0u,
              "two immutable untextured cloth meshes share one material without an atlas");
        awning.materials.front().roughnessFactor=.37f;
        Check(!cloth.InitializeSelectedGeometry(pair,diagnostic) && cloth.Materials().size()==1u,
              "a different cloth finish cannot alias the earlier material");
    }
    const auto rejectBinding = [&](const auto& registrations, const char* message) {
        Check(!mixed.InitializeSelectedGeometry(registrations, diagnostic) &&
              mixed.Materials().size() == 3u && mixed.TextureArrayCounts().baseColor == 3u, message);
    };
    const std::array duplicateBindings{oneMaterial[0], oneMaterial[0]};
    auto invalidConsumer = consumer;
    invalidConsumer.immutableMaterialAliases = duplicateBindings;
    rejectBinding(std::array{provider,invalidConsumer}, "duplicate bindings preserve the last good slot");
    invalidConsumer = consumer;
    invalidConsumer.textureSource = &world;
    rejectBinding(std::array{provider,invalidConsumer}, "asset-wide and per-material sources cannot be combined");
    auto altered = mixedAsset;
    altered.materials[0].roughnessFactor = .17f;
    invalidConsumer = consumer;
    invalidConsumer.asset = &altered;
    rejectBinding(std::array{provider,invalidConsumer}, "different roughness prevents immutable row sharing");
    altered.materials[0] = world.materials[0];
    altered.materials[0].normalTexture = -1;
    rejectBinding(std::array{provider,invalidConsumer}, "a missing normal map prevents immutable row sharing");
    rejectBinding(std::array{consumer,provider}, "a later provider cannot supply a bound material");
    invalidConsumer = consumer;
    invalidConsumer.geometryRole = horde::vulkan::raytracing::RtGeometryRole::PlayerWorldBody;
    rejectBinding(std::array{provider,invalidConsumer}, "a mutable player lane cannot bind an immutable row");

    auto unregistered = makeAsset({makeMaterial("Unregistered", 7, 201)});
    expectFailure({worldRegistration, {1u, 3u, 0u, 0u, &viewmodel, &unregistered}},
                  "not registered", "unknown texture source is rejected");
    expectFailure({{1u, 2u, 0u, 0u, &viewmodel, &world}, worldRegistration},
                  "registered earlier", "forward texture source is rejected");

    auto intermediary = makeAsset({makeMaterial("Intermediary", 7, 301)});
    expectFailure({worldRegistration,
                   {1u, 2u, 0u, 0u, &intermediary, &world},
                   {2u, 3u, 0u, 0u, &viewmodel, &intermediary}},
                  "alias chains", "texture source alias chains are rejected");
    expectFailure({worldRegistration,
                   viewmodelAliasRegistration,
                   {2u, 3u, 0u, 0u, &viewmodel}},
                  "consistent texture source", "repeated asset source conflicts are rejected");

    auto missingGroup = makeAsset({makeMaterial("MissingGroup", 99, 401)});
    expectFailure({worldRegistration, {1u, 2u, 0u, 0u, &missingGroup, &world}},
                  "absent from its provider", "consumer unknown texture group is rejected");
    auto conflictingPresence = makeAsset({
        makeMaterial("ConflictingBody", 7, 501, {{true, false, true, true}})});
    expectFailure({worldRegistration, {1u, 2u, 0u, 0u, &conflictingPresence, &world}},
                  "conflicting four-category", "consumer texture presence conflict is rejected");
    auto ungroupedTextured = makeAsset({makeMaterial("UngroupedTextured", -1, 601)});
    expectFailure({worldRegistration, {1u, 2u, 0u, 0u, &ungroupedTextured, &world}},
                  "explicit texture group", "textured ungrouped alias is rejected");
    // Explicit immutable material sharing is independent of texture-only aliasing.
    // Geometry remains separate, and every primitive retains the same GPU record.
    auto duplicate = world;
    duplicate.vertices[0].position[0] = 9.0f;
    auto trailing = makeAsset({makeMaterial("Trailing", -1, 0, {{false,false,false,false}})});
    const auto materialRegistrations = [&]() {
        return std::array<StaticRtAssetRegistration, 3>{{worldRegistration,
            {1u, 2u, 0u, 0u, &duplicate, &world}, {2u, 3u, 0u, 0u, &trailing}}};
    };
    RtStaticMeshSlot immutable;
    Check(immutable.Initialize(materialRegistrations(), diagnostic), "immutable fixture initializes");
    const auto beforeMaterials = immutable.Materials();
    const auto beforePrimitives = immutable.PrimitiveMetadata();
    const auto beforeVertices = immutable.Vertices();
    const auto beforeIndices = immutable.Indices();
    const auto beforeInstances = immutable.InstanceMetadata();
    using horde::vulkan::raytracing::RtImmutableMaterialAlias;
    using horde::vulkan::raytracing::RtMaterialGpu;
    const std::array<RtImmutableMaterialAlias,2> exactAliases{{{2u,0u},{3u,1u}}};
    Check(immutable.ShareImmutableMaterialRows(exactAliases, diagnostic), "exact converted material rows may share");
    Check(immutable.Materials().size() == 3u && immutable.Measurements().materialBytes == 3u*sizeof(RtMaterialGpu) &&
          immutable.Indices() == beforeIndices &&
          std::memcmp(immutable.Vertices().data(), beforeVertices.data(), beforeVertices.size()*sizeof(beforeVertices[0])) == 0 &&
          std::memcmp(immutable.InstanceMetadata().data(), beforeInstances.data(), sizeof(beforeInstances)) == 0,
          "immutable sharing saves only material rows; geometry and instance ownership stay identical");
    for (std::size_t i=0; i<beforePrimitives.size(); ++i)
    {
        const auto& old = beforePrimitives[i]; const auto& now = immutable.PrimitiveMetadata()[i];
        Check(old.vertexOffset == now.vertexOffset && old.indexOffset == now.indexOffset && old.indexCount == now.indexCount &&
              std::memcmp(&beforeMaterials[old.materialIndex], &immutable.Materials()[now.materialIndex], sizeof(RtMaterialGpu)) == 0,
              "every primitive including later materials preserves its exact converted GPU record");
    }
    const auto rejectAliases = [&](std::vector<RtImmutableMaterialAlias> aliases) {
        RtStaticMeshSlot rejected;
        Check(rejected.Initialize(materialRegistrations(), diagnostic), "negative immutable fixture initializes");
        const auto materials = rejected.Materials(); const auto primitives = rejected.PrimitiveMetadata();
        Check(!rejected.ShareImmutableMaterialRows(aliases, diagnostic) &&
              rejected.Materials().size() == materials.size() &&
              std::memcmp(rejected.Materials().data(), materials.data(), materials.size()*sizeof(materials[0])) == 0 &&
              std::memcmp(rejected.PrimitiveMetadata().data(), primitives.data(), primitives.size()*sizeof(primitives[0])) == 0,
              "invalid immutable aliases reject before any row or primitive changes");
    };
    rejectAliases({{2u,0u},{2u,0u}}); // duplicate consumer
    rejectAliases({{0u,0u}}); rejectAliases({{2u,4u}}); rejectAliases({{99u,0u}});
    rejectAliases({{2u,1u}}); // different exact factors and texture group
    // Same converted bytes can still form a forbidden ownership chain.
    auto thirdCopy = world;
    RtStaticMeshSlot chain;
    Check(chain.Initialize(std::array<StaticRtAssetRegistration,3>{{worldRegistration,
        {1u,2u,0u,0u,&duplicate,&world},{2u,3u,0u,0u,&thirdCopy,&world}}},diagnostic), "chain fixture initializes");
    Check(!chain.ShareImmutableMaterialRows(std::array<RtImmutableMaterialAlias,2>{{{4u,2u},{2u,0u}}},diagnostic),
          "material alias chains reject regardless of request order");
    // Include loader-derived optical fields and flags, not just base colour.
    for (unsigned field=0; field<10; ++field)
    {
        duplicate = world;
        auto& m=duplicate.materials[0];
        switch(field) {
        case 0: m.baseColorFactor[0]+=.01f;break;
        case 1: m.emissiveStrength+=.01f;break;
        case 2: m.roughnessFactor+=.01f;break;
        case 3: m.ior+=.01f;break;
        case 4: m.attenuationColor[2]+=.01f;break;
        case 5: m.normalScale+=.01f;break;
        case 6: m.textureScale[1]+=.01f;break;
        case 7: m.numericalSpawnMinimumWidth=.01f;break;
        case 8: m.numericalSpawnGeometryError=.01f;break;
        case 9: m.flags ^= 0x80000000u;break;
        }
        rejectAliases({{2u,0u}});
    }

}

void TestBoundedImmutableMeshCopy()
{
    using namespace horde::vulkan::raytracing;
    horde::scene::assets::StaticMeshAsset world;
    world.nodeTransforms.resize(1); world.materials.resize(1); world.vertices.resize(129);
    world.indices={0,1,2}; world.primitives={{0,0,3,0,0}};
    for(std::size_t i=0;i<world.vertices.size();++i) world.vertices[i].position[0]=static_cast<float>(i);
    auto body=world, view=world;
    const auto pbr=static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    std::string error;
    {
        using Region=horde::scene::assets::StaticTriangleRegion;
        auto tagged=world;
        tagged.indices={0,1,2,3,4,5,6,7,8};tagged.primitives[0].indexCount=9;
        tagged.triangleRegions={Region::Shared,Region::TombDressing,Region::ExteriorDressing};
        auto packed=std::make_shared<RtStaticMeshSlot>();
        const std::array rows{
            StaticRtAssetRegistration{21,100,pbr,0,&tagged},
            StaticRtAssetRegistration{22,101,pbr,0,&body,nullptr,RtGeometryRole::PlayerWorldBody},
            StaticRtAssetRegistration{20,102,pbr,0,&view,nullptr,RtGeometryRole::PlayerViewmodel}};
        Check(packed->Initialize(rows,error) && packed->TriangleRegions().size()==5 &&
            packed->TriangleRegions()[1]==Region::TombDressing && packed->TriangleRegions().back()==Region::Shared,
            "packed provenance follows the actual global triangle index order and defaults untagged roles to Shared");
        RtStaticMeshCopy selected;
        Check(!selected.Begin(packed,error,21,4u) && !selected.Begin(packed,error,UINT32_MAX,2u),
            "invalid region/instance cannot begin a cached selection");
        Check(selected.Begin(packed,error,21,2u),"cached selection pins admitted source without asset repacking");
        unsigned turns=0;
        while(!selected.Ready() && turns++<300u)
            Check(selected.Advance(128u,error) && selected.LastCopiedBytes()<=128u &&
                selected.LastScannedBytes()<=128u,"copy and selection scan remain individually bounded");
        auto result=selected.Take();
        const auto same=[](const auto& a,const auto& b){return a.size()==b.size() &&
            (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front()))==0);};
        Check(result && result->Indices()==std::vector<std::uint32_t>({0,1,2,6,7,8,0,1,2,0,1,2}) &&
            result->PrimitiveMetadata()[0].indexCount==6 && result->PrimitiveMetadata()[1].indexOffset==6 &&
            result->TriangleRegions()==std::vector<Region>({Region::Shared,Region::ExteriorDressing,Region::Shared,Region::Shared}),
            "cached selection removes only tagged owner triangles and remaps all later index offsets");
        Check(result && same(result->Vertices(),packed->Vertices()) &&
            same(result->Materials(),packed->Materials()) && same(result->InstanceMetadata(),packed->InstanceMetadata()) &&
            same(result->GeometryTransforms(),packed->GeometryTransforms()) &&
            same(result->PrimitiveVertexCounts(),packed->PrimitiveVertexCounts()) &&
            same(result->Vertices(RtGeometryRole::PlayerWorldBody),packed->Vertices(RtGeometryRole::PlayerWorldBody)) &&
            same(result->Vertices(RtGeometryRole::PlayerViewmodel),packed->Vertices(RtGeometryRole::PlayerViewmodel)),
            "index-only selection preserves all vertices, player roles, materials and row identities exactly");
        for(unsigned turn=0;turn<turns;++turn){
            Check(selected.Begin(packed,error,21,2u),"cached selection cancellation begins");
            for(unsigned i=0;i<turn;++i)Check(selected.Advance(128u,error),"each selected cancellation boundary advances");
            selected.Cancel();Check(!selected.Take() && packed->Indices().size()==15,
                "cancellation cannot expose partial output or change source payload");
        }
        for(unsigned bad=0;bad<3u;++bad) {
            auto malformed=tagged;
            if(bad==0u)malformed.triangleRegions.push_back(Region::Shared);
            if(bad==1u)malformed.triangleRegions[1]=static_cast<Region>(3u);
            if(bad==2u)malformed.indices[3]=UINT32_MAX;
            RtStaticMeshSlot rejected;
            Check(!rejected.Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&malformed}},error),
                "cached-source admission rejects excess/invalid labels and bad indices even on omitted triangles");
        }
        auto empty=world;empty.triangleRegions={Region::TombDressing};
        auto emptySource=std::make_shared<RtStaticMeshSlot>();
        Check(emptySource->Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&empty}},error) &&
            selected.Begin(emptySource,error,21,2u),"empty-row negative owns a valid source");
        bool success=true;unsigned turn=0;
        while(!selected.Ready() && success && turn++<300u)success=selected.Advance(128u,error);
        Check(!success && !selected.Take() && emptySource->Indices().size()==3,
            "selection cannot delete a fixed primitive row or alter its source");
        auto shared=std::make_shared<RtStaticMeshSlot>();
        Check(shared->Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&tagged},
            StaticRtAssetRegistration{19,101,pbr,0,&tagged}},error) && !selected.Begin(shared,error,21,2u),
            "one selected instance cannot drop geometry still owned by another instance");
        auto prefix=world,suffix=world;
        prefix.indices={2,1,0};prefix.triangleRegions={Region::TombDressing};
        suffix.triangleRegions={Region::TombDressing};
        auto middle=std::make_shared<RtStaticMeshSlot>();
        Check(middle->Initialize(std::array{StaticRtAssetRegistration{1,11,pbr,0,&prefix},
            StaticRtAssetRegistration{21,100,pbr,0,&tagged},
            StaticRtAssetRegistration{22,12,pbr,0,&suffix,nullptr,RtGeometryRole::PlayerWorldBody}},error),
            "middle-owner fixture admits prefix, selected owner and role-separated suffix");
        for(unsigned retry=0;retry<2u;++retry) {
            Check(selected.Begin(middle,error,21,2u),"middle-owner selection starts or retries");
            Check(selected.Advance(512u,error) && !selected.Take(),"middle-owner partial output stays private");
            if(retry==0u){selected.Cancel();continue;}
            unsigned turns=0;
            while(!selected.Ready() && turns++<300u)Check(selected.Advance(512u,error),"middle-owner selection advances");
            auto result=selected.Take();
            Check(result && result->Indices()==std::vector<std::uint32_t>({2,1,0,0,1,2,6,7,8,0,1,2}) &&
                result->TriangleRegions()==std::vector<Region>({Region::TombDressing,Region::Shared,
                    Region::ExteriorDressing,Region::TombDressing}) &&
                std::memcmp(&result->PrimitiveMetadata()[0],&middle->PrimitiveMetadata()[0],sizeof(RtPrimitiveMetadata))==0 &&
                result->PrimitiveMetadata()[1].indexOffset==3 && result->PrimitiveMetadata()[1].indexCount==6 &&
                result->PrimitiveMetadata()[2].indexOffset==9 && result->PrimitiveMetadata()[2].indexCount==3 &&
                same(result->Vertices(),middle->Vertices()) && same(result->GeometryTransforms(),middle->GeometryTransforms()) &&
                same(result->Materials(),middle->Materials()) && same(result->InstanceMetadata(),middle->InstanceMetadata()) &&
                same(result->Vertices(RtGeometryRole::PlayerWorldBody),middle->Vertices(RtGeometryRole::PlayerWorldBody)),
                "middle selection preserves foreign-tagged prefix/suffix and all identities, rebasing only affected indices after retry");
        }
    }
    auto source=std::make_shared<RtStaticMeshSlot>();
    const std::array registrations{
        StaticRtAssetRegistration{21,100,pbr,0,&world},
        StaticRtAssetRegistration{22,101,pbr,0,&body,nullptr,RtGeometryRole::PlayerWorldBody},
        StaticRtAssetRegistration{20,102,pbr,0,&view,nullptr,RtGeometryRole::PlayerViewmodel}};
    Check(source->Initialize(registrations,error),"immutable copy source includes all geometry roles");
    Check(source->TransmissionOwnersWithin({}),"opaque source needs no long-continuation owner exception");
    {
        auto pane=world;
        pane.materials[0].flags|=static_cast<std::uint32_t>(RtMaterialFlag::Transmission);
        pane.materials[0].transmissionFactor=0.f;
        RtStaticMeshSlot panes;
        Check(panes.Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&pane}},error),
            "foreign zero-strength pane fixture admits for contributor inventory");
        Check(!panes.TransmissionOwnersWithin({}) && !panes.TransmissionOwnersWithin(std::array<std::uint32_t,1>{{8}}) &&
            panes.TransmissionOwnersWithin(std::array<std::uint32_t,1>{{21}}),
            "exact transmission owner roster rejects even dormant foreign panes before a later strength change");
        Check(!RtStaticMeshSlot{}.TransmissionOwnersWithin({}),"unadmitted geometry has no usable contributor inventory");
    }
    RtStaticMeshCopy copy;
    Check(!copy.Begin({},error) && !copy.Begin(std::make_shared<RtStaticMeshSlot>(),error),
        "null or unadmitted copy source rejects");
    auto malformed=world;
    malformed.primitives={{0,0,3,0,0},{3,0,3,99,0}};
    auto failed=std::make_shared<RtStaticMeshSlot>();
    Check(!failed->Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&malformed}},error) &&
        !failed->PrimitiveMetadata().empty(),"late admission failure exercises a partially populated slot");
    Check(!copy.Begin(failed,error),"failed admission cannot become a ready immutable copy");
    copy.Cancel();
    Check(copy.Begin(source,error) && !copy.Take(),"source pins without exposing a partial slot");
    if(!copy.Ready() && copy.Advance(512u,error)) {
        Check(copy.LastCopiedBytes()<=512u && !copy.Begin(source,error) && !copy.Advance(0u,error),
            "copy is byte bounded and rejects replacement/zero budget");
        unsigned turns=1;
        while(!copy.Ready() && turns++<200u) Check(copy.Advance(512u,error) && copy.LastCopiedBytes()<=512u,
            "every immutable copy turn respects its payload budget");
        auto result=copy.Take();
        const auto same=[](const auto& a,const auto& b) {
            return a.size()==b.size() && (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front()))==0);
        };
        Check(result && same(source->InstanceMetadata(),result->InstanceMetadata()) &&
            same(source->PrimitiveMetadata(),result->PrimitiveMetadata()) &&
            same(source->GeometryTransforms(),result->GeometryTransforms()) &&
            same(source->Indices(),result->Indices()) && same(source->Materials(),result->Materials()) &&
            same(source->PrimitiveVertexCounts(),result->PrimitiveVertexCounts()) &&
            same(source->Vertices(),result->Vertices()) &&
            same(source->Vertices(RtGeometryRole::PlayerWorldBody),result->Vertices(RtGeometryRole::PlayerWorldBody)) &&
            same(source->Vertices(RtGeometryRole::PlayerViewmodel),result->Vertices(RtGeometryRole::PlayerViewmodel)) &&
            source->PayloadBytes()==result->PayloadBytes(),"completed copy preserves every admitted byte and role");
        Check(!copy.Take(),"completed immutable owner transfers once");
        {
            const auto vertexBytes=source->Measurements().vertexBytes;
            const auto copiedBefore=copy.CopiedBytes();
            Check(copy.Begin(source,error,UINT32_MAX,horde::scene::assets::kAllStaticTriangleRegions,{},true),
                "unchanged vertices can use a pinned immutable owner");
            while(!copy.Ready()) Check(copy.Advance(512u,error) && copy.LastCopiedBytes()<=512u,
                "shared-vertex metadata and indices retain bounded copy work");
            const auto sharedCopied=copy.CopiedBytes();
            auto shared=copy.Take();
            Check(shared && shared->SharesVertexPayloadWith(*source) &&
                &shared->Vertices()==&source->Vertices() &&
                &shared->Vertices(RtGeometryRole::PlayerWorldBody)==&source->Vertices(RtGeometryRole::PlayerWorldBody) &&
                &shared->Vertices(RtGeometryRole::PlayerViewmodel)==&source->Vertices(RtGeometryRole::PlayerViewmodel) &&
                shared->PayloadBytes()==source->PayloadBytes() && sharedCopied+vertexBytes==copiedBefore,
                "all three vertex domains alias their exact root and are excluded from copied bytes");
            std::shared_ptr<const RtStaticMeshSlot> sharedSource(std::move(shared));
            Check(copy.Begin(sharedSource,error),"ordinary deep copy can consume shared vertex storage");
            while(!copy.Ready()) Check(copy.Advance(512u,error),"deep copy reads aliased source getters");
            auto deep=copy.Take();
            Check(deep && same(deep->Vertices(),source->Vertices()) && !deep->SharesVertexPayloadWith(*source),
                "deep copy of shared output preserves vertices without aliasing");
            Check(copy.Begin(sharedSource,error,UINT32_MAX,horde::scene::assets::kAllStaticTriangleRegions,{},true),
                "a second shared copy flattens ownership");
            std::weak_ptr<const RtStaticMeshSlot> intermediate=sharedSource;
            while(!copy.Ready()) Check(copy.Advance(512u,error),"flattened copy advances");
            auto flattened=copy.Take();sharedSource.reset();
            Check(intermediate.expired() && flattened && flattened->SharesVertexPayloadWith(*source),
                "shared descendants retain the root without retaining intermediate index owners");
            Check(copy.Begin(source,error,UINT32_MAX,horde::scene::assets::kAllStaticTriangleRegions,{},true),
                "shared cancellation begins");
            copy.Cancel();Check(!copy.Take() && same(flattened->Vertices(),source->Vertices()),
                "cancel cannot release another admitted shared vertex lease");
        }
        for(unsigned cancelTurn=0;cancelTurn<turns;++cancelTurn) {
            Check(copy.Begin(source,error),"cancel/retry begins on preserved source");
            for(unsigned t=0;t<cancelTurn;++t) Check(copy.Advance(512u,error),"cancel boundary advances");
            copy.Cancel(); copy.Cancel(); Check(!copy.Take(),"cancellation never exposes partial geometry");
        }
        std::weak_ptr<const RtStaticMeshSlot> weak=source;
        Check(copy.Begin(source,error),"lifetime pin begins"); source.reset();
        Check(!weak.expired(),"source survives external owner release"); copy.Cancel();
        Check(weak.expired(),"cancellation releases only its source lease");
    } else Check(false,"bounded source copy must advance");
}

void TestSparseImmutableTriangleOmissions()
{
    using namespace horde::vulkan::raytracing;
    using Asset=horde::scene::assets::StaticMeshAsset;
    using Region=horde::scene::assets::StaticTriangleRegion;
    constexpr auto all=horde::scene::assets::kAllStaticTriangleRegions;
    const auto pbr=static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    Asset world;
    world.nodeTransforms.resize(1);world.materials.resize(1);world.vertices.resize(129);
    for(std::size_t i=0;i<world.vertices.size();++i)world.vertices[i].position[0]=static_cast<float>(i);
    world.indices={0,1,2,3,4,5,6,7,8,0,1,2,3,4,5,6,7,8,9,10,11};
    world.primitives={{0,0,9,0,0},{9,9,12,0,0}};
    world.triangleRegions={Region::Shared,Region::TombDressing,Region::ExteriorDressing,
        Region::TombDressing,Region::ExteriorDressing,Region::TombDressing,Region::ExteriorDressing};
    auto foreign=world;
    foreign.indices={2,1,0};foreign.primitives={{0,0,3,0,0}};
    foreign.triangleRegions={Region::ExteriorDressing};
    auto body=foreign;body.indices={0,1,2};body.triangleRegions={Region::TombDressing};
    const std::array rows{StaticRtAssetRegistration{1,11,pbr,0,&foreign},
        StaticRtAssetRegistration{21,100,pbr,0,&world},
        StaticRtAssetRegistration{22,12,pbr,0,&body,nullptr,RtGeometryRole::PlayerWorldBody}};
    auto source=std::make_shared<RtStaticMeshSlot>();std::string error;
    Check(source->Initialize(rows,error),"sparse fixture has mixed region rows and foreign prefix/body suffix");
    const auto same=[](const auto& a,const auto& b){return a.size()==b.size() &&
        (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front()))==0);};
    auto checkCopy=[&](const RtStaticMeshSlot& result) {
        Check(result.Indices()==std::vector<std::uint32_t>({2,1,0,0,1,2,3,4,5,9,10,11,0,1,2}) &&
            result.TriangleRegions()==std::vector<Region>({Region::ExteriorDressing,Region::Shared,
                Region::ExteriorDressing,Region::ExteriorDressing,Region::TombDressing}) &&
            result.PrimitiveMetadata()[0].indexOffset==0 && result.PrimitiveMetadata()[0].indexCount==3 &&
            result.PrimitiveMetadata()[1].indexOffset==3 && result.PrimitiveMetadata()[1].indexCount==3 &&
            result.PrimitiveMetadata()[2].indexOffset==6 && result.PrimitiveMetadata()[2].indexCount==6 &&
            result.PrimitiveMetadata()[3].indexOffset==12 && result.PrimitiveMetadata()[3].indexCount==3,
            "sparse mixed-region omissions retain exact order and rebase every affected primitive");
        Check(same(result.Vertices(),source->Vertices()) && same(result.Materials(),source->Materials()) &&
            same(result.InstanceMetadata(),source->InstanceMetadata()) &&
            same(result.PrimitiveVertexCounts(),source->PrimitiveVertexCounts()) &&
            same(result.GeometryTransforms(),source->GeometryTransforms()) &&
            same(result.Vertices(RtGeometryRole::PlayerWorldBody),source->Vertices(RtGeometryRole::PlayerWorldBody)) &&
            result.Measurements().indexBytes==result.Indices().size()*sizeof(std::uint32_t),
            "sparse copy preserves all admitted vertex/material/role/instance/transform bytes");
    };
    std::vector<std::uint32_t> ids{2,3,4,6};
    auto plan=RtStaticTriangleOmissions::Create(source,21,ids,error);
    Check(plan && std::ranges::equal(plan->Triangles(),ids),"sparse plan binds a valid exclusive immutable owner");
    if(!plan)return;
    ids[0]=UINT32_MAX;
    Check(plan->Triangles()[0]==2,"plan owns its IDs rather than borrowing caller mutation");
    RtStaticMeshCopy copy;
    auto equivalent=std::make_shared<RtStaticMeshSlot>();Check(equivalent->Initialize(rows,error),"equal-byte second source admits");
    Check(!copy.Begin(equivalent,error,21,all,plan) && !copy.Begin(source,error,1,all,plan) &&
        !copy.Begin(source,error,21,2u,plan),"source identity, owner and region-mask mixing reject before copying");
    unsigned turns=0;
    Check(copy.Begin(source,error,21,all,plan),"sparse copy starts with both region bits retained");
    while(!copy.Ready() && turns++<300u)
        Check(copy.Advance(128u,error) && copy.LastCopiedBytes()<=128u && copy.LastScannedBytes()<=128u,
            "sparse copy and plan scan fit the unchanged per-turn byte budget");
    Check(copy.Ready() && copy.ScannedBytes()==source->TriangleRegions().size()*17u,
        "scan accounts for indices, provenance and explicit-plan reads");
    auto result=copy.Take();Check(result!=nullptr,"only complete sparse output transfers");
    if(result)checkCopy(*result);
    for(unsigned cancel=0;cancel<turns;++cancel) {
        Check(copy.Begin(source,error,21,all,plan),"sparse cancellation/retry starts");
        for(unsigned turn=0;turn<cancel;++turn)Check(copy.Advance(128u,error),"sparse cancellation boundary advances");
        copy.Cancel();copy.Cancel();Check(!copy.Take() && source->Indices().size()==27,
            "no cancellation boundary exposes partial geometry or changes the source");
    }
    Check(copy.Begin(source,error,21,all,plan),"small scan budget negative starts");
    while(copy.CopiedBytes()<source->PayloadBytes()-sizeof(source->InstanceMetadata())-
          sizeof(source->TextureArrayCounts())-sizeof(source->Measurements())) {
        if(!copy.Advance(128u,error)){Check(false,"copy reaches scan boundary");break;}
    }
    Check(!copy.Ready() && !copy.Take() && !copy.Advance(16u,error) && copy.LastScannedBytes()==0,
        "retained region bits cannot expose a plan before its scan; too-small scan budget rejects");
    while(!copy.Ready())if(!copy.Advance(128u,error)){Check(false,"scan recovers after small budget rejection");break;}
    result=copy.Take();if(result)checkCopy(*result);else Check(false,"sparse retry transfers");

    const std::vector<std::vector<std::uint32_t>> bad{{2,2},{3,2},{0},{1},{8},{UINT32_MAX},{4,5,6,7}};
    for(const auto& invalid:bad)
        Check(!RtStaticTriangleOmissions::Create(source,21,invalid,error),
            "duplicates, unsorted, foreign, Shared, overflow and empty-row omissions reject");
    Check(!RtStaticTriangleOmissions::Create({},21,{},error) &&
        !RtStaticTriangleOmissions::Create(std::make_shared<RtStaticMeshSlot>(),21,{},error) &&
        !RtStaticTriangleOmissions::Create(source,22,std::array{8u},error),
        "null, unadmitted and dedicated player-role omissions reject");
    auto shared=std::make_shared<RtStaticMeshSlot>();
    Check(shared->Initialize(std::array{StaticRtAssetRegistration{21,100,pbr,0,&world},
        StaticRtAssetRegistration{19,101,pbr,0,&world}},error) &&
        !RtStaticTriangleOmissions::Create(shared,21,std::array{1u},error),
        "sparse omission cannot alter another instance's shared primitive owner");
    auto empty=RtStaticTriangleOmissions::Create(source,21,{},error);
    Check(empty && copy.Begin(source,error,21,all,empty),"empty sparse plan is valid complete restoration");
    unsigned fullTurns=0;
    while(!copy.Ready() && fullTurns++<300u)Check(copy.Advance(128u,error),"empty-plan restoration advances");
    result=copy.Take();Check(result && same(result->Indices(),source->Indices()) &&
        same(result->PrimitiveMetadata(),source->PrimitiveMetadata()),"empty-plan restoration is byte-identical");
    std::weak_ptr<const RtStaticMeshSlot> sourceLease=source;
    std::weak_ptr<const RtStaticTriangleOmissions> planLease=plan;
    empty.reset();Check(copy.Begin(source,error,21,all,plan),"sparse owner lifetime begins");
    source.reset();plan.reset();Check(!sourceLease.expired() && !planLease.expired(),"copy pins both exact source and plan");
    copy.Cancel();Check(sourceLease.expired() && planLease.expired(),"cancel releases both immutable leases");
}

void TestStaticPrimitiveRangeOwnership()
{
    using namespace horde::vulkan::raytracing;
    using horde::scene::assets::StaticMeshAsset;
    StaticMeshAsset asset;
    asset.nodeTransforms.resize(1);
    asset.materials.resize(3);
    asset.vertices.resize(12);
    asset.indices = {0,1,2, 0,1,2, 0,1,2, 0,2,3};
    asset.primitives = {{0,0,3,0,0}, {3,3,3,1,0}, {6,6,6,2,0}};
    for (std::size_t i = 0; i < asset.materials.size(); ++i) {
        asset.materials[i].name = "owner-" + std::to_string(i);
        asset.materials[i].baseColorTexture = static_cast<std::int32_t>(i);
        asset.materials[i].baseColorFactor[0] = 0.25f * static_cast<float>(i + 1);
    }
    const auto pbr = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    StaticRtAssetRegistration complete{21, 0x434f4c4c, pbr, 0, &asset};
    std::string diagnostic;
    RtStaticMeshSlot baseline;
    const bool baselineReady = baseline.Initialize(std::array{complete}, diagnostic);
    Check(baselineReady,
          "complete primitive ownership baseline initializes");
    if (!baselineReady) return;
    std::array<StaticRtAssetRegistration,3> owners{{
        {14, 0x434f4d4d, pbr, 0, &asset, nullptr, RtGeometryRole::Static, 0, 1},
        {15, 0x544f4d42, pbr, 0, &asset, nullptr, RtGeometryRole::Static, 1, 1},
        {16, 0x464f5253, pbr, 0, &asset, nullptr, RtGeometryRole::Static, 2, 1}}};
    RtStaticMeshSlot partitioned;
    const bool partitionReady = partitioned.Initialize(owners, diagnostic);
    Check(partitionReady,
          std::string("three independent primitive owners initialize: ") + diagnostic);
    if (!partitionReady) return;
    for (std::size_t i = 0; i < owners.size(); ++i) {
        const auto& row = partitioned.InstanceMetadata()[owners[i].instanceCustomIndex];
        Check(row.primitiveBase == i && row.primitiveCount == 1 &&
              row.stableObjectId == owners[i].stableObjectId && row.assetIndex == 0 &&
              row.flags == pbr && row.geometryRole == static_cast<std::uint32_t>(RtGeometryRole::Static),
              "zone metadata addresses exactly its indexed PBR primitive range");
        const auto& primitive = partitioned.PrimitiveMetadata()[row.primitiveBase];
        Check(primitive.indexOffset == asset.primitives[i].indexOffset &&
              primitive.indexCount == asset.primitives[i].indexCount &&
              primitive.materialIndex == i &&
              partitioned.PrimitiveVertexCounts()[row.primitiveBase] == (i == 2 ? 6 : 3),
              "range owner retains local hit indices, material and vertex span");
    }
    const auto equalBytes = [](const auto& a, const auto& b) {
        return a.size() == b.size() &&
            (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(a[0])) == 0);
    };
    Check(equalBytes(baseline.Vertices(), partitioned.Vertices()) &&
          baseline.Indices() == partitioned.Indices() &&
          equalBytes(baseline.Materials(), partitioned.Materials()) &&
          equalBytes(baseline.PrimitiveMetadata(), partitioned.PrimitiveMetadata()) &&
          baseline.GeometryTransforms() == partitioned.GeometryTransforms() &&
          baseline.Measurements().vertexBytes == partitioned.Measurements().vertexBytes &&
          baseline.Measurements().indexBytes == partitioned.Measurements().indexBytes &&
          baseline.Measurements().descriptorCount == partitioned.Measurements().descriptorCount &&
          partitioned.TextureArrayCounts().baseColor == 3,
          "primitive ownership shares byte-identical packed geometry/materials and texture allocation");
    std::reverse(owners.begin(), owners.end());
    RtStaticMeshSlot reordered;
    Check(reordered.Initialize(owners, diagnostic) &&
          equalBytes(reordered.InstanceMetadata(), partitioned.InstanceMetadata()) &&
          equalBytes(reordered.PrimitiveMetadata(), partitioned.PrimitiveMetadata()),
          "reordered range registrations preserve exact instance and primitive metadata");
    // Intentional repeated geometry remains legal (e.g. multiple instances).
    auto repeated = owners;
    repeated[0].primitiveOffset = 1;
    Check(reordered.Initialize(repeated, diagnostic) &&
          reordered.InstanceMetadata()[16].primitiveBase == 1 &&
          reordered.InstanceMetadata()[15].primitiveBase == 1,
          "overlapping immutable range instances share storage without rewriting another owner");
    const auto reject = [&](std::uint32_t offset, std::uint32_t count,
                            RtGeometryRole role, std::uint32_t flags) {
        auto invalid = complete;
        invalid.primitiveOffset = offset; invalid.primitiveCount = count;
        invalid.geometryRole = role; invalid.flags = flags;
        RtStaticMeshSlot rejected;
        Check(!rejected.Initialize(std::array{invalid}, diagnostic) &&
              diagnostic.find("primitive range") != std::string::npos,
              "invalid/empty/overflow or animated primitive range is rejected before packing");
    };
    reject(1, 0, RtGeometryRole::Static, pbr);
    reject(3, 1, RtGeometryRole::Static, pbr);
    reject(2, 2, RtGeometryRole::Static, pbr);
    reject(1, std::numeric_limits<std::uint32_t>::max(), RtGeometryRole::Static, pbr);
    reject(std::numeric_limits<std::uint32_t>::max(), 1, RtGeometryRole::Static, pbr);
    reject(0, 1, RtGeometryRole::PlayerWorldBody, pbr);
    reject(0, 1, RtGeometryRole::PlayerViewmodel, pbr);
    reject(0, 1, RtGeometryRole::Static, 0);
    auto explicitComplete = complete;
    explicitComplete.primitiveCount = 3;
    Check(reordered.Initialize(std::array{explicitComplete}, diagnostic) &&
          equalBytes(baseline.InstanceMetadata(), reordered.InstanceMetadata()),
          "explicit complete static range matches the legacy zero/zero route exactly");

    std::vector<StaticMeshAsset> fullAssets(kRtStaticAssetCapacity, asset);
    std::vector<StaticRtAssetRegistration> fullOwners;
    // One three-primitive owner plus twelve one-primitive owners: 15 rows,
    // exactly 13 unique assets. Three extra instance ranges must cost neither
    // a fourteenth asset nor duplicated metadata/geometry/material storage.
    for (std::uint32_t i = 0; i < kRtStaticAssetCapacity; ++i) {
        auto& next = fullAssets[i];
        next.materials[0].baseColorTexture = -1;
        next.materials[1].baseColorTexture = -1;
        next.materials[2].baseColorTexture = -1;
        if (i != 0) {
            next.primitives.resize(1); next.materials.resize(1);
            next.vertices.resize(3); next.indices.resize(3);
        }
        fullOwners.push_back({i, i + 100, pbr, 0, &next});
    }
    RtStaticMeshSlot fullBaseline;
    Check(fullBaseline.Initialize(fullOwners, diagnostic),
          "unchanged full static-asset ceiling initializes for ownership proof");
    for (std::uint32_t i = 0; i < 3; ++i)
        fullOwners.push_back({static_cast<std::uint32_t>(fullAssets.size())+1u+i,
                             200+i, pbr, 0, &fullAssets[0], nullptr,
                             RtGeometryRole::Static, i, 1});
    RtStaticMeshSlot fullPartition;
    Check(fullPartition.Initialize(fullOwners, diagnostic) &&
          equalBytes(fullBaseline.Vertices(), fullPartition.Vertices()) &&
          fullBaseline.Indices() == fullPartition.Indices() &&
          equalBytes(fullBaseline.Materials(), fullPartition.Materials()) &&
          equalBytes(fullBaseline.PrimitiveMetadata(), fullPartition.PrimitiveMetadata()),
          "three range aliases fit the saturated asset ceiling without extra packed rows/bytes");

    auto provider = asset;
    auto consumer = asset;
    for (std::size_t i = 0; i < 3; ++i) {
        provider.materials[i].textureGroup = static_cast<std::int32_t>(i);
        consumer.materials[i].textureGroup = static_cast<std::int32_t>(i);
        consumer.materials[i].baseColorTexture = static_cast<std::int32_t>(100 + i);
        consumer.materials[i].baseColorFactor[0] *= 0.5f;
    }
    std::array<StaticRtAssetRegistration,3> textureOwners{{
        {21, 100, pbr, 0, &provider},
        {14, 200, pbr, 0, &consumer, &provider, RtGeometryRole::Static, 0, 1},
        {15, 201, pbr, 0, &consumer, &provider, RtGeometryRole::Static, 1, 2}}};
    Check(reordered.Initialize(textureOwners, diagnostic) &&
          reordered.InstanceMetadata()[14].primitiveBase == 3 &&
          reordered.InstanceMetadata()[15].primitiveBase == 4 &&
          reordered.InstanceMetadata()[15].primitiveCount == 2 &&
          reordered.TextureArrayCounts().baseColor == 3 &&
          reordered.Materials()[4].textureLayers == reordered.Materials()[1].textureLayers &&
          reordered.Materials()[4].baseColorFactor != reordered.Materials()[1].baseColorFactor,
          "subranges retain earlier-provider texture aliases and distinct consumer material factors");
}

void TestSelectedGeometryPacking()
{
    using namespace horde::vulkan::raytracing;
    using horde::scene::assets::StaticMeshAsset;
    StaticMeshAsset source;
    source.nodeTransforms.resize(1);
    source.materials.resize(3);
    source.vertices.resize(12);
    for (std::size_t i = 0; i < source.vertices.size(); ++i)
        source.vertices[i].position[0] = static_cast<float>(i);
    source.indices = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 2, 3};
    source.primitives = {{0, 0, 3, 0, 0}, {3, 3, 3, 1, 0}, {6, 6, 6, 2, 0}};
    for (std::size_t i = 0; i < source.materials.size(); ++i) {
        source.materials[i].name = "retained-family-" + std::to_string(i);
        source.materials[i].textureGroup = static_cast<std::int32_t>(i);
        source.materials[i].baseColorTexture = static_cast<std::int32_t>(i);
    }
    const auto preserved = source;
    const auto pbr = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    std::array<StaticRtAssetRegistration, 2> owners{{
        {14, 100, pbr, 0, &source, nullptr, RtGeometryRole::Static, 0, 1},
        {16, 102, pbr, 0, &source, nullptr, RtGeometryRole::Static, 2, 1}}};
    RtStaticMeshSlot selected;
    std::string diagnostic;
    const bool packed = selected.InitializeSelectedGeometry(owners, diagnostic);
    Check(packed, std::string("selected zone geometry admits: ") + diagnostic);
    if (!packed) return;
    Check(selected.Vertices().size() == 9 && selected.Indices().size() == 9 &&
          selected.PrimitiveMetadata().size() == 2 &&
          selected.Measurements().vertexBytes == 9 * sizeof(StaticRtVertex) &&
          selected.Measurements().indexBytes == 9 * sizeof(std::uint32_t),
          "retired primitive contributes no candidate geometry bytes or primitive rows");
    Check(selected.InstanceMetadata()[14].primitiveBase == 0 &&
          selected.InstanceMetadata()[16].primitiveBase == 1 &&
          selected.InstanceMetadata()[14].primitiveCount == 1 &&
          selected.InstanceMetadata()[16].primitiveCount == 1,
          "source ranges remap to their exact compacted owners");
    if (selected.Vertices().size() == 9 && selected.PrimitiveMetadata().size() == 2) {
        Check(selected.Vertices()[3].position[0] == 6 &&
              selected.PrimitiveMetadata()[1].vertexOffset == 3 &&
              selected.PrimitiveMetadata()[1].indexOffset == 3 &&
              selected.PrimitiveVertexCounts()[1] == 6 &&
              selected.Indices() == std::vector<std::uint32_t>({0,1,2,0,1,2,0,2,3}),
              "compaction retains local indices and the complete referenced vertex spans");
    }
    const auto equalBytes = [](const auto& a, const auto& b) {
        return a.size() == b.size() && (a.empty() ||
            std::memcmp(a.data(), b.data(), a.size() * sizeof(a[0])) == 0);
    };
    Check(equalBytes(source.vertices, preserved.vertices) && source.indices == preserved.indices &&
          equalBytes(source.primitives, preserved.primitives),
          "zone packing never mutates the archived/native source geometry");
    RtStaticMeshSlot legacy;
    Check(legacy.Initialize(owners, diagnostic) && legacy.Vertices().size() == 12 &&
          legacy.PrimitiveMetadata().size() == 3 &&
          equalBytes(legacy.Materials(), selected.Materials()) &&
          legacy.TextureArrayCounts().baseColor == selected.TextureArrayCounts().baseColor,
          "legacy range packing and shared material/texture identity are unchanged");
    const auto before = selected;
    std::reverse(owners.begin(), owners.end());
    Check(selected.InitializeSelectedGeometry(owners, diagnostic) &&
          equalBytes(before.Vertices(), selected.Vertices()) &&
          equalBytes(before.InstanceMetadata(), selected.InstanceMetadata()),
          "registration order does not reorder a source's retained geometry");
    auto overlap = owners;
    overlap[0].primitiveOffset = 0;
    Check(selected.InitializeSelectedGeometry(overlap, diagnostic) &&
          selected.Vertices().size() == 3 && selected.Indices().size() == 3 &&
          selected.PrimitiveMetadata().size() == 1 &&
          selected.InstanceMetadata()[14].primitiveBase == selected.InstanceMetadata()[16].primitiveBase,
          "overlapping instances own one retained primitive payload");
    const StaticRtAssetRegistration complete{21, 200, pbr, 0, &source};
    RtStaticMeshSlot completeLegacy;
    Check(completeLegacy.Initialize(std::array{complete}, diagnostic) &&
          selected.InitializeSelectedGeometry(std::array{complete}, diagnostic) &&
          equalBytes(completeLegacy.Vertices(), selected.Vertices()) &&
          equalBytes(completeLegacy.PrimitiveMetadata(), selected.PrimitiveMetadata()) &&
          equalBytes(completeLegacy.InstanceMetadata(), selected.InstanceMetadata()) &&
          completeLegacy.Indices() == selected.Indices(),
          "full selection remains byte-identical to complete asset packing");
    const auto admitted = selected;
    const auto reject = [&](const auto& invalid) {
        Check(!selected.InitializeSelectedGeometry(invalid, diagnostic) &&
              !diagnostic.empty() && equalBytes(admitted.Vertices(), selected.Vertices()) &&
              equalBytes(admitted.InstanceMetadata(), selected.InstanceMetadata()) &&
              equalBytes(admitted.PrimitiveMetadata(), selected.PrimitiveMetadata()) &&
              admitted.PrimitiveVertexCounts() == selected.PrimitiveVertexCounts() &&
              admitted.GeometryTransforms() == selected.GeometryTransforms() &&
              equalBytes(admitted.Materials(), selected.Materials()) &&
              admitted.TextureArrayCounts().baseColor == selected.TextureArrayCounts().baseColor &&
              admitted.TextureArrayCounts().normal == selected.TextureArrayCounts().normal &&
              admitted.TextureArrayCounts().orm == selected.TextureArrayCounts().orm &&
              admitted.TextureArrayCounts().emissive == selected.TextureArrayCounts().emissive &&
              admitted.Indices() == selected.Indices(),
              "failed candidate leaves every previously admitted route and payload intact");
    };
    const std::array<std::uint32_t,2> disconnected{{0,2}};
    auto oneOwner = complete;
    oneOwner.primitiveSelection = disconnected;
    Check(selected.InitializeSelectedGeometry(std::array{oneOwner}, diagnostic) &&
          selected.InstanceMetadata()[21].primitiveCount == 2 &&
          selected.InstanceMetadata()[21].primitiveBase == 0 &&
          selected.PrimitiveMetadata().size() == 2 && selected.Vertices().size() == 9 &&
          selected.Indices() == std::vector<std::uint32_t>({0,1,2,0,1,2,0,2,3}) &&
          equalBytes(admitted.Materials(), selected.Materials()),
          "one owner selects disconnected source families with exact decode and shared material identity");
    // Put the admitted baseline back before each failure-atomic assertion.
    Check(selected.InitializeSelectedGeometry(std::array{complete}, diagnostic),
          "complete owner remains reconstructible after disconnected selection");
    RtStaticMeshSlot legacySelection = admitted;
    Check(!legacySelection.Initialize(std::array{oneOwner}, diagnostic) &&
          !diagnostic.empty() && equalBytes(admitted.Vertices(), legacySelection.Vertices()) &&
          equalBytes(admitted.PrimitiveMetadata(), legacySelection.PrimitiveMetadata()),
          "legacy packing rejects explicit selection without clobbering admitted data");
    const auto rejectList = [&](std::span<const std::uint32_t> list) {
        auto invalid = oneOwner; invalid.primitiveSelection = list;
        reject(std::array{invalid});
    };
    const std::array<std::uint32_t,2> duplicateList{{0,0}}, reversedList{{2,0}},
        outsideList{{0,3}}, overflowList{{0,UINT32_MAX}};
    rejectList(duplicateList); rejectList(reversedList); rejectList(outsideList); rejectList(overflowList);
    auto invalidSelection = oneOwner;
    invalidSelection.primitiveCount = 1; reject(std::array{invalidSelection});
    invalidSelection = oneOwner; invalidSelection.primitiveOffset = 1; reject(std::array{invalidSelection});
    invalidSelection = oneOwner; invalidSelection.geometryRole = RtGeometryRole::PlayerWorldBody;
    reject(std::array{invalidSelection});
    invalidSelection = oneOwner; invalidSelection.flags = 0; reject(std::array{invalidSelection});
    const std::array<std::uint32_t,1> middle{{1}};
    auto interleavingOwner = complete;
    interleavingOwner.instanceCustomIndex = 14; interleavingOwner.primitiveSelection = middle;
    reject(std::array{oneOwner, interleavingOwner});
    auto overlappingOwner = oneOwner;
    overlappingOwner.instanceCustomIndex = 14;
    Check(selected.InitializeSelectedGeometry(std::array{oneOwner,overlappingOwner}, diagnostic) &&
          selected.PrimitiveMetadata().size() == 2 && selected.Vertices().size() == 9 &&
          selected.InstanceMetadata()[21].primitiveBase == selected.InstanceMetadata()[14].primitiveBase &&
          selected.InstanceMetadata()[21].primitiveCount == 2,
          "two identical disconnected owners share one exact packed payload");
    Check(selected.InitializeSelectedGeometry(std::array{complete}, diagnostic),
          "baseline restored after overlapping selection");
    reject(std::span<const StaticRtAssetRegistration>{});
    auto bad = owners;
    bad[0].primitiveCount = std::numeric_limits<std::uint32_t>::max(); reject(bad);
    bad = owners; bad[0].geometryRole = RtGeometryRole::PlayerViewmodel; reject(bad);
    bad = owners; bad[0].instanceCustomIndex = bad[1].instanceCustomIndex; reject(bad);
    bad = owners; bad[0].asset = nullptr; reject(bad);
    auto invalidSource = source;
    bad = owners; for (auto& owner : bad) owner.asset = &invalidSource;
    invalidSource.primitives[2].indexOffset = std::numeric_limits<std::uint32_t>::max(); reject(bad);
    invalidSource = source; invalidSource.primitives[2].indexCount = 5; reject(bad);
    invalidSource = source; invalidSource.indices[6] = 6; reject(bad);
    invalidSource = source; invalidSource.primitives[2].vertexOffset = 2; reject(bad);
    invalidSource = source; invalidSource.primitives[2].materialIndex = 3; reject(bad);
    invalidSource = source; invalidSource.primitives[2].nodeTransformIndex = 1; reject(bad);

    auto consumer = source;
    for (auto& material : consumer.materials) material.baseColorFactor[0] = .5f;
    const std::array<StaticRtAssetRegistration, 3> aliased{{
        {21, 200, pbr, 0, &source, nullptr, RtGeometryRole::Static, 0, 1},
        {14, 100, pbr, 0, &consumer, &source, RtGeometryRole::Static, 2, 1},
        {16, 102, pbr, 0, &consumer, &source, RtGeometryRole::Static, 2, 1}}};
    Check(selected.InitializeSelectedGeometry(aliased, diagnostic) &&
          selected.Vertices().size() == 9 && selected.PrimitiveMetadata().size() == 2 &&
          selected.TextureArrayCounts().baseColor == 3 &&
          selected.Materials()[5].textureLayers == selected.Materials()[2].textureLayers &&
          selected.Materials()[5].baseColorFactor != selected.Materials()[2].baseColorFactor,
          "selected providers retain alias families without duplicate consumer geometry/textures");
}

void TestGeometryRolePartitioning()
{
    using horde::scene::assets::StaticMaterial;
    using horde::scene::assets::StaticMeshAsset;
    using horde::vulkan::raytracing::RtGeometryRole;
    using horde::vulkan::raytracing::kRtStaticAssetCapacity;
    using horde::vulkan::raytracing::RtInstanceFlag;
    using horde::vulkan::raytracing::RtStaticMeshSlot;
    using horde::vulkan::raytracing::StaticRtAssetRegistration;

    const auto makeAsset = [](std::string_view prefix, std::size_t materialCount) {
        StaticMeshAsset asset;
        asset.nodeTransforms.resize(1u);
        asset.materials.resize(materialCount);
        asset.vertices.resize(materialCount * 3u);
        asset.indices.resize(materialCount * 3u);
        for (std::size_t i = 0u; i < materialCount; ++i)
        {
            asset.materials[i].name = std::string(prefix) + std::to_string(i);
            asset.primitives.push_back({static_cast<std::uint32_t>(i * 3u),
                                        static_cast<std::uint32_t>(i * 3u), 3u,
                                        static_cast<std::uint32_t>(i), 0u});
            asset.indices[i * 3u + 0u] = 0u;
            asset.indices[i * 3u + 1u] = 1u;
            asset.indices[i * 3u + 2u] = 2u;
        }
        return asset;
    };
    const auto staticPbr = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    auto staticAsset = makeAsset("static", 1u);
    auto worldAsset = makeAsset("world", 2u);
    auto viewmodelAsset = makeAsset("viewmodel", 2u);
    const StaticRtAssetRegistration staticRegistration{
        0u, 1u, 0u, 0u, &staticAsset, nullptr, RtGeometryRole::Static};
    const StaticRtAssetRegistration worldRegistration{
        1u, 2u, staticPbr, 0u, &worldAsset, nullptr, RtGeometryRole::PlayerWorldBody};
    const StaticRtAssetRegistration viewmodelRegistration{
        2u, 3u, staticPbr, 0u, &viewmodelAsset, nullptr, RtGeometryRole::PlayerViewmodel};
    const StaticRtAssetRegistration worldDuplicate{
        3u, 4u, staticPbr, 0u, &worldAsset, nullptr, RtGeometryRole::PlayerWorldBody};

    std::string diagnostic;
    RtStaticMeshSlot slot;
    Check(slot.Initialize(std::array<StaticRtAssetRegistration, 4u>{{
              staticRegistration, worldRegistration, viewmodelRegistration, worldDuplicate}}, diagnostic),
          std::string("static/world/viewmodel streams initialize: ") + diagnostic);
    Check(slot.Vertices().size() == staticAsset.vertices.size() &&
              slot.Vertices(RtGeometryRole::PlayerWorldBody).size() == worldAsset.vertices.size() &&
              slot.Vertices(RtGeometryRole::PlayerViewmodel).size() == viewmodelAsset.vertices.size() &&
              slot.Vertices(static_cast<RtGeometryRole>(255u)).empty(),
          "role vertex vectors are separate and invalid role lookup is safe");
    const auto& primitiveMetadata = slot.PrimitiveMetadata();
    const auto& primitiveVertexCounts = slot.PrimitiveVertexCounts();
    Check(primitiveMetadata.size() == 5u && primitiveVertexCounts ==
              std::vector<std::uint32_t>{3u, 3u, 3u, 3u, 3u} &&
              primitiveMetadata[0u].vertexOffset == 0u &&
              primitiveMetadata[1u].vertexOffset == 0u &&
              primitiveMetadata[2u].vertexOffset == 3u &&
              primitiveMetadata[3u].vertexOffset == 0u &&
              primitiveMetadata[4u].vertexOffset == 3u,
          "primitive vertex offsets and counts stay local to each role stream");
    Check(slot.InstanceMetadata()[0u].geometryRole == static_cast<std::uint32_t>(RtGeometryRole::Static) &&
              slot.InstanceMetadata()[1u].geometryRole == static_cast<std::uint32_t>(RtGeometryRole::PlayerWorldBody) &&
              slot.InstanceMetadata()[2u].geometryRole == static_cast<std::uint32_t>(RtGeometryRole::PlayerViewmodel) &&
              slot.InstanceMetadata()[1u].primitiveBase == slot.InstanceMetadata()[3u].primitiveBase,
          "instance metadata records role identity and duplicate role routes");
    Check(slot.Measurements().vertexBytes ==
              (staticAsset.vertices.size() + worldAsset.vertices.size() + viewmodelAsset.vertices.size()) *
                  sizeof(horde::scene::assets::StaticRtVertex),
          "vertex byte measurement totals independent role streams");

    const auto expectFailure = [&](std::vector<StaticRtAssetRegistration> registrations,
                                   std::string_view fragment, std::string_view label) {
        RtStaticMeshSlot failed;
        diagnostic.clear();
        const bool initialized = failed.Initialize(registrations, diagnostic);
        Check(!initialized && diagnostic.find(fragment) != std::string::npos,
              std::string(label) + ": " + diagnostic);
    };
    expectFailure({worldRegistration,
                   {3u, 4u, staticPbr, 0u, &worldAsset, nullptr, RtGeometryRole::Static}},
                  "consistent geometry role", "duplicate asset role conflict is rejected");
    auto otherWorld = makeAsset("other-world", 1u);
    expectFailure({worldRegistration,
                   {3u, 4u, staticPbr, 0u, &otherWorld, nullptr, RtGeometryRole::PlayerWorldBody}},
                  "only one unique PlayerWorldBody", "multiple unique world-body assets are rejected");
    expectFailure({{0u, 1u, 0u, 0u, &staticAsset, nullptr,
                    static_cast<RtGeometryRole>(255u)}},
                  "invalid geometry role", "invalid geometry role is rejected");
    expectFailure({{0u, 1u, 0u, 0u, &worldAsset, nullptr, RtGeometryRole::PlayerWorldBody}},
                  "requires the StaticPbr flag", "player role without StaticPbr is rejected");

    auto invalidSpan = makeAsset("invalid-span", 1u);
    invalidSpan.primitives[0u].vertexOffset = static_cast<std::uint32_t>(invalidSpan.vertices.size());
    expectFailure({{0u, 1u, 0u, 0u, &invalidSpan}},
                  "empty or out-of-range asset-local vertex span",
                  "empty asset-local primitive span is rejected");

    std::vector<StaticMeshAsset> capacityAssets;
    std::vector<StaticRtAssetRegistration> capacityRegistrations;
    capacityAssets.reserve(kRtStaticAssetCapacity + 1u);
    capacityRegistrations.reserve(kRtStaticAssetCapacity + 1u);
    for (std::uint32_t i = 0u; i <= kRtStaticAssetCapacity; ++i)
    {
        capacityAssets.push_back(makeAsset("capacity", 1u));
        capacityRegistrations.push_back({i, i + 1u, 0u, 0u, &capacityAssets.back(), nullptr,
                                          RtGeometryRole::Static});
    }
    expectFailure(capacityRegistrations,
                  "static assets exceed " + std::to_string(kRtStaticAssetCapacity),
                  "static asset capacity remains generated and bounded");
}

void TestAccessorRangeRejectsOverflow()
{
    std::uint8_t byte = 0u;
    cgltf_buffer buffer{};
    buffer.data = &byte;
    buffer.size = std::numeric_limits<std::size_t>::max();
    cgltf_buffer_view view{};
    view.buffer = &buffer;
    view.size = std::numeric_limits<std::size_t>::max();
    cgltf_accessor accessor{};
    accessor.buffer_view = &view;
    accessor.type = cgltf_type_scalar;
    accessor.component_type = cgltf_component_type_r_32f;
    accessor.count = 4u;
    accessor.stride = std::numeric_limits<std::size_t>::max() / 2u;

    std::string diagnostic;
    Check(!horde::scene::assets::ValidateAccessorRange(accessor, 0u, diagnostic),
          "accessor range validation rejects overflowing count/stride arithmetic");
    Check(diagnostic == "Static GLB accessor data is out of range.",
          "overflowing accessor range uses the bounded range diagnostic");
}

void TestUnsupportedAlphaMaterialIsRejected(
    const std::filesystem::path& temporaryRoot,
    const horde::scene::assets::AssetManifest& manifest)
{
    const auto alpha = RewriteGlb(
        temporaryRoot, "alpha-mask.glb", "{\"name\":\"FixtureMaterial\"",
        "{\"alphaMode\":\"MASK\",\"name\":\"FixtureMaterial\"");
    ExpectAssetFailure(alpha, manifest,
                       "Static GLB material 0 uses unsupported alphaMode; only OPAQUE is supported.");
}

void TestCyclicNodeGraphIsRejectedBeforeTraversal(
    const std::filesystem::path& temporaryRoot)
{
    const auto cyclic = RewriteGlb(
        temporaryRoot, "cyclic-node.glb", "{\"name\":\"grip\",\"rotation\"",
        "{\"name\":\"grip\",\"children\":[0],\"rotation\"");
    const auto manifest = kFixtureRoot / "valid.manifest.json";
#if defined(_WIN32)
    const std::string executable = executablePath.string();
    const std::string cyclicArgument = cyclic.string();
    const std::string manifestArgument = manifest.string();
    _putenv_s("HORDE_TEST_CYCLIC_PATH", cyclicArgument.c_str());
    _putenv_s("HORDE_TEST_CYCLIC_MANIFEST", manifestArgument.c_str());
    const char* arguments[]{executable.c_str(), nullptr};
    const int result = static_cast<int>(_spawnv(_P_WAIT, executable.c_str(), arguments));
    _putenv_s("HORDE_TEST_CYCLIC_PATH", "");
    _putenv_s("HORDE_TEST_CYCLIC_MANIFEST", "");
#else
    const std::string command = "\"" + executablePath.string() +
        "\" --probe-cyclic \"" + cyclic.string() + "\" \"" + manifest.string() + "\"";
    const int result = std::system(command.c_str());
#endif
    Check(result == 0,
          std::string("cyclic node graph is rejected cleanly before recursive world-transform traversal; child result=") +
              std::to_string(result));
}

void TestAcceptedStaticGlbContract(const horde::scene::assets::AssetManifest& manifest)
{
    using horde::scene::assets::StaticMeshAsset;
    using horde::scene::assets::StaticRtVertex;
    StaticMeshAsset asset;
    std::string diagnostic;
    Check(StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", manifest, asset, diagnostic),
          std::string("valid multi-geometry GLB loads: ") + diagnostic);
    Check(sizeof(StaticRtVertex) == 64u, "StaticRtVertex is exactly 64 bytes");
    Check(asset.vertices.size() == 8u && asset.indices.size() == 12u,
          "both 16-bit and 32-bit indexed primitives are expanded into the static asset");
    Check(asset.primitives.size() == 2u && asset.primitives[0].indexCount == 6u &&
              asset.primitives[1].indexCount == 6u,
          "multiple meshes and primitives retain independent records");
    Check(asset.primitives[0].vertexOffset == 0u && asset.primitives[1].vertexOffset == 4u &&
              asset.primitives[0].materialIndex == 0u && asset.primitives[1].materialIndex == 0u,
          "primitive offsets and material mapping are deterministic");
    Check(asset.nodeTransforms.size() == 3u && asset.sockets.size() == 1u &&
              asset.sockets[0].name == "grip",
          "TRS, matrix, and named socket nodes are retained");
    Check(asset.nodeTransforms[0].world[12] == 1.0f && asset.nodeTransforms[0].world[13] == 2.0f &&
              asset.nodeTransforms[0].world[14] == 3.0f &&
              asset.nodeTransforms[2].world[12] == 4.0f && asset.nodeTransforms[2].world[13] == 5.0f &&
              asset.nodeTransforms[2].world[14] == 6.0f,
          "node TRS and matrix transforms use the glTF column-major contract");
    Check(asset.vertices[0].position == std::array<float, 4u>{{1.0f, 2.0f, 3.0f, 1.0f}} &&
              asset.vertices[4].position == std::array<float, 4u>{{4.0f, 5.0f, 6.0f, 1.0f}},
          "node transforms are baked exactly once into runtime positions");
    Check(asset.bounds.minimum == std::array<float, 3u>{{1.0f, 2.0f, 3.0f}} &&
              asset.bounds.maximum == std::array<float, 3u>{{5.0f, 6.0f, 6.0f}},
          "asset bounds are computed from baked positions");
    Check(asset.materials.size() == 1u, "one PBR material is retained");
    if (!asset.materials.empty())
    {
        const auto& material = asset.materials[0];
        Check(material.baseColorFactor == std::array<float, 4u>{{0.2f, 0.3f, 0.4f, 0.8f}},
              "base colour factor is decoded");
        Check(material.metallicFactor == 0.7f && material.roughnessFactor == 0.18f &&
                  material.occlusionStrength == 0.6f,
              "metallic, roughness, and occlusion factors are decoded");
        Check(material.transmissionFactor == 0.73f && material.ior == 1.61f &&
                  material.thicknessFactor == 0.42f && material.attenuationDistance == 2.5f &&
                  material.attenuationColor == std::array<float, 3u>{{0.8f, 0.9f, 1.0f}} &&
                  material.roughnessFactor == 0.18f,
              "KHR dielectric fields are decoded and audited sidecar overrides are applied");
        Check(material.emissiveStrength == 2.0f,
              "audited manifest material override replaces KHR emissive strength");
        Check((material.flags & 512u) != 0u,
              "thin-wall sidecar intent reaches the generated material ABI flag");
        Check(material.baseColorTexture == 0 && material.normalTexture == 0 &&
                  material.ormTexture == 0 && material.emissiveTexture == 0,
              "four runtime texture categories receive deterministic layers");
    }
}

void TestMaterialBaseColorAuthoring(const std::filesystem::path& temporaryRoot,
                                   const horde::scene::assets::AssetManifest& manifest)
{
    using namespace horde::scene::assets;
    StaticMeshAsset baseline, authored;
    std::string diagnostic;
    Check(StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", manifest, baseline, diagnostic),
          "base-colour authoring has an admitted control asset");
    const auto path = RewriteManifest(temporaryRoot, "base-colour.manifest.json",
        "\"roughnessFactor\": 0.18", "\"roughnessFactor\": 0.18, \"baseColorFactor\": [0.5,0.5,0.5,1]");
    AssetManifest candidate;
    const bool parsed = AssetManifest::Load(path, candidate, diagnostic);
    Check(parsed, std::string("linear base-colour sidecar is admitted: ") + diagnostic);
    const bool loaded = parsed && StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", candidate, authored, diagnostic);
    Check(loaded && authored.materials[0].baseColorFactor == std::array<float,4>{{.5f,.5f,.5f,1.f}},
          "named base-colour authoring reaches the native PBR factor without changing encoded texels");
    if (loaded) {
        Check(authored.indices == baseline.indices && authored.vertices.size() == baseline.vertices.size() &&
              std::memcmp(authored.vertices.data(), baseline.vertices.data(), baseline.vertices.size()*sizeof(StaticRtVertex)) == 0 &&
              authored.bounds.minimum == baseline.bounds.minimum && authored.bounds.maximum == baseline.bounds.maximum,
              "base-colour authoring preserves exact geometry, UVs, tangents and support bounds");
        Check(authored.materials[0].baseColorTexture == baseline.materials[0].baseColorTexture &&
              authored.materials[0].roughnessFactor == baseline.materials[0].roughnessFactor &&
              authored.materials[0].flags == baseline.materials[0].flags,
              "base-colour authoring preserves texture routing, roughness and optical flags");
        candidate = manifest;
        MaterialOverride unrelated;
        unrelated.material = "UnrelatedMaterial";
        unrelated.hasBaseColorFactor = true;
        unrelated.baseColorFactor = {{.5f,.5f,.5f,1.f}};
        candidate.materialOverrides.push_back(unrelated);
        Check(StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", candidate, authored, diagnostic) &&
              authored.materials[0].baseColorFactor == std::array<float,4>{{.2f,.3f,.4f,.8f}},
              "a named colour override does not alter an unrelated material");
    }
    std::string colourOnly = ReadText(kFixtureRoot / "valid.manifest.json");
    const auto overridesBegin = colourOnly.find("\"materialOverrides\"");
    const auto overridesEnd = colourOnly.rfind(']');
    Check(overridesBegin != std::string::npos && overridesEnd != std::string::npos,
          "colour-only test preserves the complete manifest outside its named overrides");
    if (overridesBegin != std::string::npos && overridesEnd != std::string::npos) {
        colourOnly.replace(overridesBegin, overridesEnd-overridesBegin+1u,
            "\"materialOverrides\": [{\"material\":\"FixtureMaterial\",\"baseColorFactor\":[0.5,0.5,0.5,1]}]");
        const auto onlyPath = temporaryRoot / "colour-only.manifest.json";
        WriteText(onlyPath, colourOnly);
        Check(AssetManifest::Load(onlyPath, candidate, diagnostic) &&
              candidate.materialOverrides.size() == 1u && candidate.materialOverrides[0].hasBaseColorFactor,
              "base-colour-only authoring is a complete optional override");
    }
    for (const std::string_view value : {"[0,0,0,1]", "[1,1,1,1]"}) {
        const auto edge = RewriteManifest(temporaryRoot, "base-colour-edge.manifest.json",
            "\"roughnessFactor\": 0.18", "\"roughnessFactor\": 0.18, \"baseColorFactor\": " + std::string(value));
        Check(AssetManifest::Load(edge, candidate, diagnostic), "finite base-colour boundary factors are admitted");
    }
    for (const std::string_view value : {"[]", "[1,1,1]", "[1,1,1,1,1]", "[-0.1,1,1,1]",
            "[1,1.01,1,1]", "[1,1,1,2]", "[1e40,1,1,1]", "[1,null,1,1]", "[1,\"1\",1,1]"}) {
        const auto invalid = RewriteManifest(temporaryRoot, "base-colour-invalid.manifest.json",
            "\"roughnessFactor\": 0.18", "\"roughnessFactor\": 0.18, \"baseColorFactor\": " + std::string(value));
        Check(!AssetManifest::Load(invalid, candidate, diagnostic), "invalid colour array lengths/types/ranges reject admission");
    }
}

void TestMaterialNormalAndTextureAuthoring(const std::filesystem::path& temporaryRoot,
                                          const horde::scene::assets::AssetManifest& manifest)
{
    using namespace horde::scene::assets;
    StaticMeshAsset asset;
    std::string diagnostic;
    Check(StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", manifest, asset, diagnostic) &&
              asset.materials[0].normalScale == 1.0f &&
              asset.materials[0].textureScale == std::array<float, 2u>{{1.0f, 1.0f}},
          "missing normal scale and texture authoring preserve the baseline defaults");
    for (const float scale : {0.0f, 0.5f, 1.0f, 2.0f, -0.5f})
    {
        const auto path = RewriteGlb(temporaryRoot, "normal-scale.glb",
            "\"normalTexture\":{\"index\":0}",
            "\"normalTexture\":{\"index\":0,\"scale\":" + std::to_string(scale) + "}");
        Check(StaticMeshAsset::Load(path, manifest, asset, diagnostic) &&
                  asset.materials[0].normalScale == scale,
              std::string("glTF finite signed normal scale survives import: ") + diagnostic);
    }
    const auto invalidScale = RewriteGlb(temporaryRoot, "normal-scale-overflow.glb",
        "\"normalTexture\":{\"index\":0}",
        "\"normalTexture\":{\"index\":0,\"scale\":1e40}");
    ExpectAssetFailure(invalidScale, manifest,
                       "Static GLB material 0 contains a non-finite PBR factor.");
    const auto nonzeroUv = RewriteGlb(temporaryRoot, "normal-uv1.glb",
        "\"normalTexture\":{\"index\":0}",
        "\"normalTexture\":{\"index\":0,\"texCoord\":1}");
    ExpectAssetFailure(nonzeroUv, manifest,
        "Static GLB material 0 requires unsupported texture coordinates/transform; bake textures to TEXCOORD_0.");
    const auto transformedUv = RewriteGlb(temporaryRoot, "normal-transform.glb",
        "\"normalTexture\":{\"index\":0}",
        "\"normalTexture\":{\"index\":0,\"extensions\":{\"KHR_texture_transform\":{\"scale\":[2,2]}}}");
    ExpectAssetFailure(transformedUv, manifest,
        "Static GLB material 0 requires unsupported texture coordinates/transform; bake textures to TEXCOORD_0.");

    const auto overridePath = RewriteManifest(temporaryRoot, "surface-authoring.manifest.json",
        "\"roughnessFactor\": 0.18", "\"roughnessFactor\": 0.18, \"normalScale\": -2, \"textureScale\": [2,0.5]");
    AssetManifest authored;
    Check(AssetManifest::Load(overridePath, authored, diagnostic) &&
              authored.materialOverrides[0].hasNormalScale &&
              authored.materialOverrides[0].hasTextureScale,
          std::string("material authoring sidecar parses explicit presence: ") + diagnostic);
    Check(StaticMeshAsset::Load(kFixtureRoot / "valid-multi.glb", authored, asset, diagnostic) &&
              asset.materials[0].normalScale == -2.0f &&
              asset.materials[0].textureScale == std::array<float, 2u>{{2.0f, 0.5f}},
          "named sidecar overrides reach material factors without adding texture layers");
    for (const std::string_view value : {"[0,1]", "[-1,1]", "[1025,1]", "[1e40,1]", "[1]", "[1,1,1]"})
    {
        const auto path = RewriteManifest(temporaryRoot, "bad-texture-scale.manifest.json",
            "\"roughnessFactor\": 0.18",
            "\"roughnessFactor\": 0.18, \"textureScale\": " + std::string(value));
        AssetManifest invalid;
        Check(!AssetManifest::Load(path, invalid, diagnostic),
              "invalid UV authoring sizes/ranges reject the manifest");
    }
    const auto invalidOverride = RewriteManifest(temporaryRoot, "bad-normal-scale.manifest.json",
        "\"roughnessFactor\": 0.18", "\"roughnessFactor\": 0.18, \"normalScale\": 1e40");
    Check(!AssetManifest::Load(invalidOverride, authored, diagnostic),
          "normal strength cannot overflow float storage through sidecar parsing");

    // The fixture shares each accessor across two meshes. Changing its normal
    // tests both imported primitives, including the former +/-X fallback failure.
    for (const std::array<float, 3u> normal : {
             std::array<float, 3u>{{1,0,0}}, std::array<float, 3u>{{-1,0,0}},
             std::array<float, 3u>{{0,1,0}}, std::array<float, 3u>{{0,-1,0}},
             std::array<float, 3u>{{0,0,1}}, std::array<float, 3u>{{0,0,-1}}})
    {
        auto parts = ReadGlbParts();
        const auto mapOffset = parts.json.find("\"normalTexture\":{\"index\":0},");
        parts.json.erase(mapOffset, std::string_view("\"normalTexture\":{\"index\":0},").size());
        for (std::size_t offset = parts.json.find("\"TANGENT\":2,"); offset != std::string::npos;
             offset = parts.json.find("\"TANGENT\":2,"))
            parts.json.erase(offset, std::string_view("\"TANGENT\":2,").size());
        for (std::size_t vertex = 0u; vertex < 4u; ++vertex)
            for (std::size_t axis = 0u; axis < 3u; ++axis)
                WriteFloat(parts.binary, 48u + vertex * 12u + axis * 4u, normal[axis]);
        const auto path = temporaryRoot / "unmapped-no-tangent.glb";
        WriteGlb(path, std::move(parts.json), std::move(parts.binary));
        const bool loaded = StaticMeshAsset::Load(path, manifest, asset, diagnostic);
        Check(loaded, std::string("unmapped principal normal has stable tangent fallback: ") + diagnostic);
        if (!loaded) continue;
        Check(asset.materials[0].normalTexture == -1 && asset.materials[0].normalScale == 1.0f,
              "absent normal maps retain explicit absence and default strength");
        for (const auto& vertex : asset.vertices)
        {
            float dot = 0.0f, length = 0.0f;
            for (std::size_t axis = 0u; axis < 3u; ++axis)
            {
                dot += vertex.normal[axis] * vertex.tangent[axis];
                length += vertex.tangent[axis] * vertex.tangent[axis];
            }
            Check(NearlyEqual(dot, 0.0f) && NearlyEqual(length, 1.0f) && vertex.tangent[3] == 1.0f,
                  "unmapped tangent is finite/unit/perpendicular with defined handedness");
        }
    }
    for (const float sign : {-1.0f, 1.0f, 0.0f, 0.5f})
    {
        auto parts = ReadGlbParts();
        for (std::size_t vertex = 0u; vertex < 4u; ++vertex)
            WriteFloat(parts.binary, 96u + vertex * 16u + 12u, sign);
        const auto path = temporaryRoot / "tangent-sign.glb";
        WriteGlb(path, std::move(parts.json), std::move(parts.binary));
        const bool loaded = StaticMeshAsset::Load(path, manifest, asset, diagnostic);
        if (sign == -1.0f || sign == 1.0f)
            Check(loaded && asset.vertices[0].tangent[3] == sign,
                  "both authored tangent handedness signs survive node baking");
        else
            Check(!loaded && diagnostic == "Static GLB primitive 0 tangent handedness must be -1 or 1.",
                  "undefined tangent handedness is rejected rather than silently normalized");
    }
    auto degenerate = ReadGlbParts();
    for (std::size_t axis = 0u; axis < 3u; ++axis)
        WriteFloat(degenerate.binary, 96u + axis * 4u, 0.0f);
    const auto degeneratePath = temporaryRoot / "degenerate-tangent.glb";
    WriteGlb(degeneratePath, std::move(degenerate.json), std::move(degenerate.binary));
    ExpectAssetFailure(degeneratePath, manifest,
                       "Static GLB primitive 0 has a degenerate tangent after node transform.");
}

void TestThickDielectricTopology(const std::filesystem::path& temporaryRoot,
                                 const horde::scene::assets::AssetManifest& sourceManifest)
{
    auto manifest = sourceManifest;
    manifest.materialOverrides.clear();
    manifest.budgets.maxIndices = 48u;
    manifest.lods[0].maxTriangles = 16u;
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;
    const auto closed = WriteClosedDielectricGlb(
        temporaryRoot, "closed-dielectric-lod0.runtime.glb", false, false);
    Check(horde::scene::assets::StaticMeshAsset::Load(closed, manifest, asset, diagnostic),
          std::string("closed manifold thick dielectric loads: ") + diagnostic);
    Check(asset.materials.size() == 1u &&
              (asset.materials[0].flags & 1024u) != 0u &&
              (asset.materials[0].flags & 4096u) != 0u,
          "validated outward closed unit cube receives both closed-volume and derived rectangular-volume certification");
    const auto& cubeMaterial = asset.materials[0];
    Check(cubeMaterial.numericalSpawnMinimumWidth > 0.9999f &&
              cubeMaterial.numericalSpawnMinimumWidth < 1.0f &&
              cubeMaterial.numericalSpawnGeometryError > 0.0f &&
              cubeMaterial.numericalSpawnGeometryError < 1e-10f,
          "unit cube certificate rounds clearance down and measured error up");
    horde::vulkan::raytracing::RtStaticMeshSlot slot;
    const horde::vulkan::raytracing::StaticRtAssetRegistration registration{
        0u, 1u, 0u, 0u, &asset, nullptr};
    Check(slot.Initialize(std::array{registration}, diagnostic),
          std::string("certified material uploads: ") + diagnostic);
    if (slot.Materials().size() == 1u)
        Check(slot.Materials()[0].iorThicknessAttenuationDistance[3] ==
                  cubeMaterial.numericalSpawnMinimumWidth &&
                  slot.Materials()[0].attenuationColor[3] ==
                  cubeMaterial.numericalSpawnGeometryError &&
                  slot.Materials()[0].iorThicknessAttenuationDistance[1] ==
                  cubeMaterial.thicknessFactor,
              "GPU numerical lanes preserve loader bounds and separate authored thickness");
    for (int mutation : {1, 2})
    {
        const auto malformed = WriteClosedDielectricGlb(
            temporaryRoot, "near-rectangular-lod0.runtime.glb", false, false,
            true, 1.0f, 0, {}, false, mutation);
        Check(horde::scene::assets::StaticMeshAsset::Load(malformed, manifest, asset, diagnostic) &&
                  (asset.materials[0].flags & 1024u) != 0u &&
                  (asset.materials[0].flags & 4096u) == 0u &&
                  asset.materials[0].numericalSpawnMinimumWidth == 0.0f &&
                  asset.materials[0].numericalSpawnGeometryError == 0.0f,
              "closed near-rectangular shear/warp does not acquire an unsafe numerical certificate");
    }

    const auto tetrahedron = WriteClosedDielectricGlb(
        temporaryRoot, "closed-tetrahedron-lod0.runtime.glb", false, false,
        true, 0.1f, 0, {}, true);
    Check(horde::scene::assets::StaticMeshAsset::Load(
              tetrahedron, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 1024u) != 0u &&
              (asset.materials[0].flags & 4096u) == 0u,
          std::string("closed tetrahedron keeps ordinary closed-volume certification without rectangular certification: ") +
              diagnostic);

    const auto oversizedThickness = WriteClosedDielectricGlb(
        temporaryRoot, "oversized-thickness-lod0.runtime.glb", false, false,
        true, 1.0001f);
    Check(horde::scene::assets::StaticMeshAsset::Load(
              oversizedThickness, manifest, asset, diagnostic) &&
              (asset.materials[0].flags & 1024u) != 0u &&
              (asset.materials[0].flags & 4096u) != 0u &&
              asset.materials[0].thicknessFactor == 1.0001f &&
              asset.materials[0].numericalSpawnMinimumWidth < 1.0f &&
              asset.materials[0].numericalSpawnMinimumWidth > 0.9999f,
          std::string("numerical clearance derives from geometry, not a larger authored optical thickness: ") +
              diagnostic);

    const auto open = WriteClosedDielectricGlb(
        temporaryRoot, "open-dielectric-lod0.runtime.glb", true, false);
    ExpectAssetFailureContains(
        open, manifest,
        {"material 'ClosedGlass' component 1", "node 'Root' primitive 0",
         "boundary edge", "set thinWall"});

    const auto nonManifold = WriteClosedDielectricGlb(
        temporaryRoot, "non-manifold-dielectric-lod0.runtime.glb", false, true);
    ExpectAssetFailureContains(
        nonManifold, manifest,
        {"material 'ClosedGlass' component 1", "node 'Root' primitive 0",
         "referenced more than twice"});

    const auto inward = WriteClosedDielectricGlb(
        temporaryRoot, "inward-dielectric-lod0.runtime.glb", false, false,
        true, 1.0f, 1);
    ExpectAssetFailureContains(
        inward, manifest,
        {"material 'ClosedGlass' component 1", "node 'Root' primitive 0",
         "inward-wound after baked node transforms", "reverse every triangle winding"});

    const auto flipped = WriteClosedDielectricGlb(
        temporaryRoot, "single-face-flipped-dielectric-lod0.runtime.glb", false,
        false, true, 1.0f, 2);
    ExpectAssetFailureContains(
        flipped, manifest,
        {"material 'ClosedGlass' component 1", "node 'Root' primitive 0",
         "used once in each direction"});

    const auto transformed = WriteClosedDielectricGlb(
        temporaryRoot, "valid-transformed-dielectric-lod0.runtime.glb", false,
        false, true, 1.0f, 0,
        ",\"matrix\":[2,0,0,0,0,3,0,0,0,0,4,0,1,2,3,1]");
    const bool transformedLoaded = horde::scene::assets::StaticMeshAsset::Load(
        transformed, manifest, asset, diagnostic);
    Check(transformedLoaded,
          std::string("outward thick dielectric remains valid after positive baked transform: ") + diagnostic);

    const auto millimetre = WriteClosedDielectricGlb(
        temporaryRoot, "millimetre-dielectric-lod0.runtime.glb", false, false,
        true, 1.0f, 0,
        ",\"matrix\":[0.001,0,0,0,0,0.006,0,0,0,0,0.004,0,-9.1,-0.3,-15.2,1]");
    const bool millimetreLoaded = horde::scene::assets::StaticMeshAsset::Load(
        millimetre, manifest, asset, diagnostic);
    Check(millimetreLoaded,
          std::string("one-to-six millimetre closed dielectric remains valid after baking: ") + diagnostic);

    const auto negativeScale = WriteClosedDielectricGlb(
        temporaryRoot, "negative-scale-dielectric-lod0.runtime.glb", false,
        false, true, 1.0f, 0, ",\"scale\":[-1,1,1]");
    ExpectAssetFailure(
        negativeScale, manifest,
        "Static GLB node 'Root' has a negative-determinant transform; bake the reflection and reverse triangle winding/normals before runtime import.");
}

void TestBakedNodeTransformAndUnitScale(const std::filesystem::path& temporaryRoot)
{
    constexpr float kInvSqrtTwo = 0.70710678118f;
    auto parts = ReadGlbParts();
    for (std::size_t vertexIndex = 0u; vertexIndex < 4u; ++vertexIndex)
    {
        const std::size_t normalOffset = 48u + vertexIndex * 12u;
        WriteFloat(parts.binary, normalOffset, kInvSqrtTwo);
        WriteFloat(parts.binary, normalOffset + 4u, 0.0f);
        WriteFloat(parts.binary, normalOffset + 8u, kInvSqrtTwo);
        const std::size_t tangentOffset = 96u + vertexIndex * 16u;
        WriteFloat(parts.binary, tangentOffset, kInvSqrtTwo);
        WriteFloat(parts.binary, tangentOffset + 4u, 0.0f);
        WriteFloat(parts.binary, tangentOffset + 8u, -kInvSqrtTwo);
        WriteFloat(parts.binary, tangentOffset + 12u, 1.0f);
    }
    const std::string_view sourceMatrix =
        "\"matrix\":[1,0,0,0,0,1,0,0,0,0,1,0,4,5,6,1]";
    const std::string_view transformedMatrix =
        "\"matrix\":[2,0,0,0,0,0,3,0,0,-4,0,0,4,5,6,1]";
    const auto matrixOffset = parts.json.find(sourceMatrix);
    Check(matrixOffset != std::string::npos, "node transform mutation source exists");
    if (matrixOffset != std::string::npos)
        parts.json.replace(matrixOffset, sourceMatrix.size(), transformedMatrix);
    const auto transformedGlb = temporaryRoot / "rotated-nonuniform.glb";
    WriteGlb(transformedGlb, std::move(parts.json), std::move(parts.binary));

    const auto scaledManifestPath = RewriteManifest(
        temporaryRoot, "two-metres.manifest.json", "\"metresPerUnit\": 1.0", "\"metresPerUnit\": 2.0");
    horde::scene::assets::AssetManifest manifest;
    std::string diagnostic;
    Check(horde::scene::assets::AssetManifest::Load(scaledManifestPath, manifest, diagnostic),
          std::string("two-metre manifest loads: ") + diagnostic);
    horde::scene::assets::StaticMeshAsset asset;
    Check(horde::scene::assets::StaticMeshAsset::Load(
              transformedGlb, manifest, asset, diagnostic),
          std::string("rotated non-uniform GLB loads: ") + diagnostic);
    if (asset.vertices.size() >= 6u && asset.nodeTransforms.size() >= 3u && !asset.sockets.empty())
    {
        Check(asset.nodeTransforms[0].world[12] == 2.0f &&
                  asset.nodeTransforms[0].world[13] == 4.0f &&
                  asset.nodeTransforms[0].world[14] == 6.0f &&
                  asset.nodeTransforms[2].world[12] == 8.0f &&
                  asset.nodeTransforms[2].world[13] == 10.0f &&
                  asset.nodeTransforms[2].world[14] == 12.0f,
              "metresPerUnit scales every node world translation");
        Check(asset.sockets[0].world[12] == 2.0f &&
                  asset.sockets[0].world[13] == 4.0f &&
                  asset.sockets[0].world[14] == 6.0f,
              "metresPerUnit scales socket world translation");
        Check(asset.vertices[4].position == std::array<float, 4u>{{8.0f, 10.0f, 12.0f, 1.0f}} &&
                  asset.vertices[5].position == std::array<float, 4u>{{12.0f, 10.0f, 12.0f, 1.0f}},
              "rotation, non-uniform scale, translation, and unit scale bake into positions once");
        Check(NearlyEqual(asset.vertices[4].normal[0], 0.89442719f) &&
                  NearlyEqual(asset.vertices[4].normal[1], -0.44721359f) &&
                  NearlyEqual(asset.vertices[4].normal[2], 0.0f),
              "inverse-transpose produces the hand-checked non-uniform rotated normal");
        Check(NearlyEqual(asset.vertices[4].tangent[0], 0.44721359f) &&
                  NearlyEqual(asset.vertices[4].tangent[1], 0.89442719f) &&
                  NearlyEqual(asset.vertices[4].tangent[2], 0.0f),
              "node linear transform produces the hand-checked tangent");
    }
}

void TestExactLodSuffixSelection(const std::filesystem::path& temporaryRoot)
{
    const auto manifestPath = RewriteManifest(
        temporaryRoot, "colliding-lods.manifest.json",
        "\"name\": \"lod0\", \"maxTriangles\": 8",
        "\"name\": \"lod1\", \"maxTriangles\": 3 }, { \"name\": \"lod10\", \"maxTriangles\": 8");
    horde::scene::assets::AssetManifest manifest;
    std::string diagnostic;
    Check(horde::scene::assets::AssetManifest::Load(manifestPath, manifest, diagnostic),
          std::string("colliding LOD manifest loads: ") + diagnostic);

    const auto runtimeGlb = temporaryRoot / "fixture_lod10.runtime.glb";
    WriteBytes(runtimeGlb, ReadBytes(kFixtureRoot / "valid-multi.glb"));
    horde::scene::assets::StaticMeshAsset asset;
    const bool loaded = horde::scene::assets::StaticMeshAsset::Load(
        runtimeGlb, manifest, asset, diagnostic);
    Check(loaded,
          std::string("exact LOD suffix selects lod10 rather than substring lod1: ") + diagnostic);
}

void TestMalformedAndUnsupportedGlbs(const std::filesystem::path& temporaryRoot,
                                     const horde::scene::assets::AssetManifest& manifest)
{
    ExpectAssetFailure(kFixtureRoot / "bad-magic.glb", manifest,
                       "Static GLB header magic is not 'glTF'.");
    ExpectAssetFailure(kFixtureRoot / "bad-version.glb", manifest,
                       "Static GLB version must be 2.");
    ExpectAssetFailure(kFixtureRoot / "bad-chunk.glb", manifest,
                       "Static GLB chunks are malformed or truncated.");

    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "bad-accessor.glb", "\"POSITION\":0", "\"POSITION\":99"), manifest,
        "Static GLB contains an out-of-range accessor or index reference.");

    auto parts = ReadGlbParts();
    parts.binary[192u] = 9u;
    const auto badIndex = temporaryRoot / "bad-index.glb";
    WriteGlb(badIndex, std::move(parts.json), std::move(parts.binary));
    ExpectAssetFailure(badIndex, manifest, "Static GLB failed cgltf structural validation.");

    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "bad-mode.glb", "\"material\":0,\"mode\":4", "\"material\":0,\"mode\":1"), manifest,
        "Static GLB primitive 0 mode must be TRIANGLES.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "missing-normal.glb", "\"NORMAL\":1,", ""), manifest,
        "Static GLB primitive 0 is missing NORMAL.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "missing-uv.glb", "\"TEXCOORD_0\":3", "\"TEXCOORD_1\":3"), manifest,
        "Static GLB primitive 0 is missing TEXCOORD_0.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "missing-tangent.glb", "\"TANGENT\":2,", ""), manifest,
        "Static GLB primitive 0 uses a normal texture but is missing TANGENT.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "non-finite-transform.glb", "\"translation\":[1,2,3]", "\"translation\":[1e40,2,3]"), manifest,
        "Static GLB node 'Root' contains a non-finite transform.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "negative-scale.glb", "\"translation\":[1,2,3]", "\"translation\":[1,2,3],\"scale\":[-1,1,1]"), manifest,
        "Static GLB node 'Root' has a negative-determinant transform; bake the reflection and reverse triangle winding/normals before runtime import.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "missing-socket.glb", "\"name\":\"grip\"", "\"name\":\"not-grip\""), manifest,
        "Static GLB is missing required socket 'grip'.");

    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "sparse.glb", "\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"",
                   "\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\",\"sparse\":{\"count\":1,\"indices\":{\"bufferView\":4,\"componentType\":5123},\"values\":{\"bufferView\":0}}"),
        manifest, "Static GLB accessor 0 uses sparse data, which is unsupported.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "morph.glb", "\"material\":0,\"mode\":4", "\"material\":0,\"mode\":4,\"targets\":[{\"POSITION\":0}]"),
        manifest, "Static GLB primitive 0 uses morph targets, which are unsupported.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "draco.glb", "\"material\":0,\"mode\":4",
                   "\"material\":0,\"mode\":4,\"extensions\":{\"KHR_draco_mesh_compression\":{\"bufferView\":0,\"attributes\":{\"POSITION\":0}}}"),
        manifest, "Static GLB primitive 0 uses Draco compression, which is unsupported.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "meshopt.glb", "\"buffer\":0,\"byteOffset\":0,\"byteLength\":48",
                   "\"buffer\":0,\"byteOffset\":0,\"byteLength\":48,\"extensions\":{\"KHR_meshopt_compression\":{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48,\"byteStride\":12,\"count\":4,\"mode\":\"ATTRIBUTES\",\"filter\":\"NONE\"}}"),
        manifest, "Static GLB buffer view 0 uses meshopt compression, which is unsupported.");
    ExpectAssetFailure(
        RewriteGlb(temporaryRoot, "unknown-required-extension.glb",
                   "\"extensionsRequired\":[", "\"extensionsRequired\":[\"EXT_unknown_required\","),
        manifest, "Static GLB requires unsupported extension 'EXT_unknown_required'.");
}

void TestBudgetFailures(const std::filesystem::path& temporaryRoot,
                        const horde::scene::assets::AssetManifest& validManifest)
{
    using horde::scene::assets::AssetManifest;
    AssetManifest manifest;
    std::string diagnostic;

    const auto vertexManifest = RewriteManifest(
        temporaryRoot, "vertex-budget.manifest.json", "\"maxVertices\": 16", "\"maxVertices\": 7");
    Check(AssetManifest::Load(vertexManifest, manifest, diagnostic), "vertex budget manifest loads");
    horde::scene::assets::StaticMeshAsset rejectedVertexAsset;
    Check(!horde::scene::assets::StaticMeshAsset::Load(
              kFixtureRoot / "valid-multi.glb", manifest, rejectedVertexAsset, diagnostic) &&
              diagnostic == "Static GLB exceeds manifest maxVertices capacity.",
          "vertex budget overflow is rejected with the capacity diagnostic");
    Check(rejectedVertexAsset.vertices.empty() && rejectedVertexAsset.indices.empty() &&
              rejectedVertexAsset.primitives.empty() && rejectedVertexAsset.materials.empty() &&
              rejectedVertexAsset.nodeTransforms.empty(),
          "geometry budgets are preflighted before material, transform, vertex, or index decoding");

    const auto primitiveManifest = RewriteManifest(
        temporaryRoot, "primitive-budget.manifest.json", "\"maxPrimitives\": 4", "\"maxPrimitives\": 1");
    Check(AssetManifest::Load(primitiveManifest, manifest, diagnostic), "primitive budget manifest loads");
    ExpectAssetFailure(kFixtureRoot / "valid-multi.glb", manifest,
                       "Static GLB exceeds manifest maxPrimitives capacity.");

    const auto twoMaterials = RewriteGlb(
        temporaryRoot, "material-overflow.glb", "}],\"meshes\"",
        "},{\"name\":\"UnusedMaterial\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1],\"metallicFactor\":0,\"roughnessFactor\":1}}],\"meshes\""
    );
    const auto materialManifest = RewriteManifest(
        temporaryRoot, "material-budget.manifest.json", "\"maxMaterials\": 4", "\"maxMaterials\": 1");
    Check(AssetManifest::Load(materialManifest, manifest, diagnostic), "material budget manifest loads");
    ExpectAssetFailure(twoMaterials, manifest,
                       "Static GLB exceeds manifest maxMaterials capacity.");

    auto textureParts = ReadGlbParts();
    const auto texturesOffset = textureParts.json.find("\"textures\":[{\"source\":0}]");
    const auto baseColorOffset = textureParts.json.find("\"baseColorTexture\":{\"index\":0}");
    Check(texturesOffset != std::string::npos && baseColorOffset != std::string::npos,
          "texture overflow mutation sources exist");
    textureParts.json.replace(texturesOffset, std::string_view("\"textures\":[{\"source\":0}]").size(),
                              "\"textures\":[{\"source\":0},{\"source\":0}]");
    const auto adjustedBaseColorOffset = textureParts.json.find("\"baseColorTexture\":{\"index\":0}");
    textureParts.json.replace(adjustedBaseColorOffset,
                              std::string_view("\"baseColorTexture\":{\"index\":0}").size(),
                              "\"baseColorTexture\":{\"index\":1}");
    const auto categoryLocalTexture = temporaryRoot / "category-local-texture.glb";
    WriteGlb(categoryLocalTexture, textureParts.json, textureParts.binary);
    const auto textureManifest = RewriteManifest(
        temporaryRoot, "texture-budget.manifest.json", "\"maxTextureLayersPerKind\": 4", "\"maxTextureLayersPerKind\": 1");
    Check(AssetManifest::Load(textureManifest, manifest, diagnostic), "texture budget manifest loads");
    horde::scene::assets::StaticMeshAsset boundaryAsset;
    Check(horde::scene::assets::StaticMeshAsset::Load(
              categoryLocalTexture, manifest, boundaryAsset, diagnostic),
          std::string("one category-local layer meets a capacity of one even at global texture index 1: ") + diagnostic);
    Check(!boundaryAsset.materials.empty() && boundaryAsset.materials[0].baseColorTexture == 0,
          "global glTF texture index 1 is remapped to category-local baseColor layer 0");

    const auto materialsOffset = textureParts.json.find("}],\"meshes\"");
    Check(materialsOffset != std::string::npos, "texture material overflow mutation source exists");
    if (materialsOffset != std::string::npos)
    {
        textureParts.json.replace(
            materialsOffset, std::string_view("}],\"meshes\"").size(),
            "},{\"name\":\"SecondBaseColor\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}],\"meshes\"");
    }
    const auto secondPrimitiveOffset = textureParts.json.find("\"indices\":5,\"material\":0");
    Check(secondPrimitiveOffset != std::string::npos, "second primitive material mutation source exists");
    if (secondPrimitiveOffset != std::string::npos)
    {
        textureParts.json.replace(secondPrimitiveOffset,
                                  std::string_view("\"indices\":5,\"material\":0").size(),
                                  "\"indices\":5,\"material\":1");
    }
    const auto textureOverflow = temporaryRoot / "texture-overflow.glb";
    WriteGlb(textureOverflow, std::move(textureParts.json), std::move(textureParts.binary));
    ExpectAssetFailure(textureOverflow, manifest,
                       "Static GLB exceeds manifest maxTextureLayersPerKind capacity for baseColor.");

    const auto indexManifest = RewriteManifest(
        temporaryRoot, "index-budget.manifest.json", "\"maxIndices\": 24", "\"maxIndices\": 11");
    Check(AssetManifest::Load(indexManifest, manifest, diagnostic), "index budget manifest loads");
    ExpectAssetFailure(kFixtureRoot / "valid-multi.glb", manifest,
                       "Static GLB exceeds manifest maxIndices capacity.");

    const auto lodManifest = RewriteManifest(
        temporaryRoot, "lod-budget.manifest.json", "\"maxTriangles\": 8", "\"maxTriangles\": 3");
    Check(AssetManifest::Load(lodManifest, manifest, diagnostic), "LOD budget manifest loads");
    ExpectAssetFailure(kFixtureRoot / "valid-multi.glb", manifest,
                       "Static GLB exceeds selected LOD 'lod0' maxTriangles capacity.");

    const auto socketManifestPath = RewriteManifest(
        temporaryRoot, "socket.manifest.json", "[\"grip\"]", "[\"blade_grip\"]");
    Check(AssetManifest::Load(socketManifestPath, manifest, diagnostic), "missing socket manifest loads");
    ExpectAssetFailure(kFixtureRoot / "valid-multi.glb", manifest,
                       "Static GLB is missing required socket 'blade_grip'.");

    (void)validManifest;
}

void TestProductionDielectricFixture()
{
    horde::scene::assets::AssetManifest manifest;
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;
    Check(horde::scene::assets::AssetManifest::Load(
              kDielectricFixtureRoot / "asset.manifest.json", manifest, diagnostic),
          std::string("production dielectric manifest loads: ") + diagnostic);
    Check(horde::scene::assets::StaticMeshAsset::Load(
              kDielectricFixtureRoot / "closed-glass-lod0.runtime.glb",
              manifest, asset, diagnostic),
          std::string("closed/manifold production dielectric fixture loads: ") + diagnostic);
    Check(asset.primitives.size() == 1u && asset.materials.size() == 1u &&
              asset.indices.size() == 36u && asset.materials[0].transmissionFactor > 0.9f &&
              asset.materials[0].thicknessFactor > 0.0f && asset.materials[0].ior > 1.0f,
          "production dielectric fixture keeps one closed twelve-triangle volume and KHR material properties");
}

void TestLanternGeometryQualityProfile()
{
    using horde::scene::assets::AssetManifest;
    using horde::scene::assets::StaticMeshAsset;
    using horde::vulkan::raytracing::DielectricQuality;
    using horde::vulkan::raytracing::RtMaterialFlag;
    using horde::vulkan::raytracing::RtStaticMeshSlot;
    using horde::vulkan::raytracing::SelectLanternGeometryForQuality;
    using horde::vulkan::raytracing::StaticRtAssetRegistration;

    const auto lanternDirectory = kDielectricFixtureRoot.parent_path() / "reward-lantern-body";
    AssetManifest manifest;
    StaticMeshAsset source;
    std::string diagnostic;
    Check(AssetManifest::Load(lanternDirectory / "asset.manifest.json", manifest, diagnostic),
          std::string("canonical reward lantern manifest loads: ") + diagnostic);
    diagnostic.clear();
    Check(StaticMeshAsset::Load(
              lanternDirectory / "reward-lantern-body-lod0.runtime.glb",
              manifest, source, diagnostic),
          std::string("canonical reward lantern runtime asset loads: ") + diagnostic);
    if (source.primitives.empty() || source.materials.empty()) return;

    const auto sameVertex = [](const auto& a, const auto& b) {
        return a.position == b.position && a.normal == b.normal &&
               a.tangent == b.tangent && a.uv0 == b.uv0;
    };
    const auto sameMaterial = [](const auto& a, const auto& b) {
        return a.name == b.name && a.baseColorFactor == b.baseColorFactor &&
               a.emissiveFactor == b.emissiveFactor &&
               a.attenuationColor == b.attenuationColor &&
               a.emissiveStrength == b.emissiveStrength &&
               a.metallicFactor == b.metallicFactor &&
               a.roughnessFactor == b.roughnessFactor &&
               a.occlusionStrength == b.occlusionStrength &&
               a.normalScale == b.normalScale && a.textureScale == b.textureScale &&
               a.transmissionFactor == b.transmissionFactor && a.ior == b.ior &&
               a.thicknessFactor == b.thicknessFactor &&
               a.attenuationDistance == b.attenuationDistance &&
               a.numericalSpawnMinimumWidth == b.numericalSpawnMinimumWidth &&
               a.numericalSpawnGeometryError == b.numericalSpawnGeometryError &&
               a.baseColorTexture == b.baseColorTexture &&
               a.normalTexture == b.normalTexture && a.ormTexture == b.ormTexture &&
               a.emissiveTexture == b.emissiveTexture &&
               a.textureGroup == b.textureGroup && a.flags == b.flags;
    };
    const auto samePrimitive = [](const auto& a, const auto& b) {
        return a.vertexOffset == b.vertexOffset && a.indexOffset == b.indexOffset &&
               a.indexCount == b.indexCount && a.materialIndex == b.materialIndex &&
               a.nodeTransformIndex == b.nodeTransformIndex;
    };
    const auto sameNode = [](const auto& a, const auto& b) {
        return a.name == b.name && a.world == b.world;
    };
    const auto sameSocket = [](const auto& a, const auto& b) {
        return a.name == b.name && a.nodeTransformIndex == b.nodeTransformIndex &&
               a.world == b.world;
    };
    const auto sameAsset = [&](const StaticMeshAsset& a, const StaticMeshAsset& b) {
        return a.vertices.size() == b.vertices.size() &&
               std::equal(a.vertices.begin(), a.vertices.end(), b.vertices.begin(), sameVertex) &&
               a.indices == b.indices && a.materials.size() == b.materials.size() &&
               std::equal(a.materials.begin(), a.materials.end(), b.materials.begin(), sameMaterial) &&
               a.primitives.size() == b.primitives.size() &&
               std::equal(a.primitives.begin(), a.primitives.end(), b.primitives.begin(), samePrimitive) &&
               a.nodeTransforms.size() == b.nodeTransforms.size() &&
               std::equal(a.nodeTransforms.begin(), a.nodeTransforms.end(), b.nodeTransforms.begin(), sameNode) &&
               a.sockets.size() == b.sockets.size() &&
               std::equal(a.sockets.begin(), a.sockets.end(), b.sockets.begin(), sameSocket) &&
               a.bounds.minimum == b.bounds.minimum && a.bounds.maximum == b.bounds.maximum;
    };
    const auto countNamedMaterial = [](const StaticMeshAsset& asset, std::string_view name) {
        return static_cast<std::size_t>(std::count_if(
            asset.materials.begin(), asset.materials.end(),
            [name](const auto& material) { return material.name == name; }));
    };
    const auto glassMaterialIndex = [](const StaticMeshAsset& asset) {
        const auto found = std::find_if(asset.materials.begin(), asset.materials.end(),
            [](const auto& material) { return material.name == "LanternGlass"; });
        return static_cast<std::size_t>(found - asset.materials.begin());
    };
    const auto hasOnlyValidPrimitiveReferences = [](const StaticMeshAsset& asset) {
        return std::all_of(asset.primitives.begin(), asset.primitives.end(),
            [&asset](const auto& primitive) {
                return primitive.materialIndex < asset.materials.size();
            });
    };

    StaticMeshAsset high = source;
    diagnostic = "stale diagnostic";
    Check(SelectLanternGeometryForQuality(high, DielectricQuality::High, diagnostic) &&
              diagnostic.empty() && sameAsset(high, source),
          "High lantern geometry profile is an exact no-op");

    const std::size_t glassIndex = glassMaterialIndex(source);
    Check(countNamedMaterial(source, "LanternGlass") == 1u &&
              source.materials[glassIndex].transmissionFactor > 0.0f &&
              (source.materials[glassIndex].flags &
                  static_cast<std::uint32_t>(RtMaterialFlag::Transmission)) != 0u &&
              std::any_of(source.primitives.begin(), source.primitives.end(),
                  [glassIndex](const auto& primitive) { return primitive.materialIndex == glassIndex; }) &&
              std::any_of(source.primitives.begin(), source.primitives.end(),
                  [glassIndex](const auto& primitive) { return primitive.materialIndex != glassIndex; }),
          "canonical lantern includes named pane primitives and retained body primitives");
    if (countNamedMaterial(source, "LanternGlass") != 1u) return;

    StaticMeshAsset mobile = source;
    diagnostic.clear();
    Check(SelectLanternGeometryForQuality(mobile, DielectricQuality::Mobile, diagnostic),
          std::string("Mobile lantern profile selects successfully: ") + diagnostic);
    StaticMeshAsset highOff = source;
    Check(SelectLanternGeometryForQuality(highOff, DielectricQuality::High, diagnostic, false) &&
              sameAsset(highOff, mobile),
          "High glass Off removes only panes and preserves the exact Mobile open-aperture geometry/data");
    StaticMeshAsset mobileOff = source;
    Check(SelectLanternGeometryForQuality(mobileOff, DielectricQuality::Mobile, diagnostic, false) &&
              sameAsset(mobileOff, mobile),
          "Mobile glass Off retains the same physical open apertures without altering body or sockets");
    const StaticMeshAsset filteredBefore = mobile;
    Check(SelectLanternGeometryForQuality(mobile, DielectricQuality::High, diagnostic, true) &&
              sameAsset(mobile, filteredBefore),
          "High On no-op cannot revive panes in a previously filtered Mobile asset; rebuild reloads canonical source");
    const auto retainedSourcePrimitive = [glassIndex](const auto& primitive) {
        return primitive.materialIndex != glassIndex;
    };
    std::vector<horde::scene::assets::StaticPrimitiveRecord> expectedPrimitives;
    std::copy_if(source.primitives.begin(), source.primitives.end(),
                 std::back_inserter(expectedPrimitives), retainedSourcePrimitive);
    Check(mobile.primitives.size() == expectedPrimitives.size() &&
              std::equal(mobile.primitives.begin(), mobile.primitives.end(),
                         expectedPrimitives.begin(), samePrimitive) &&
              hasOnlyValidPrimitiveReferences(mobile) &&
              std::none_of(mobile.primitives.begin(), mobile.primitives.end(),
                  [&mobile](const auto& primitive) {
                      return mobile.materials[primitive.materialIndex].name == "LanternGlass";
                  }),
          "Mobile removes every named LanternGlass primitive in stable order");
    Check(mobile.vertices.size() == source.vertices.size() &&
              std::equal(mobile.vertices.begin(), mobile.vertices.end(), source.vertices.begin(), sameVertex) &&
              mobile.indices == source.indices && mobile.materials.size() == source.materials.size() &&
              std::equal(mobile.materials.begin(), mobile.materials.end(), source.materials.begin(), sameMaterial) &&
              mobile.nodeTransforms.size() == source.nodeTransforms.size() &&
              std::equal(mobile.nodeTransforms.begin(), mobile.nodeTransforms.end(), source.nodeTransforms.begin(), sameNode) &&
              mobile.sockets.size() == source.sockets.size() &&
              std::equal(mobile.sockets.begin(), mobile.sockets.end(), source.sockets.begin(), sameSocket),
          "Mobile retains vertex/UV/index/material/node/socket data and authored order exactly");
    const auto hasPrimitiveUsingMaterial = [](const StaticMeshAsset& asset, std::string_view name) {
        return std::any_of(asset.primitives.begin(), asset.primitives.end(),
            [&asset, name](const auto& primitive) {
                if (primitive.materialIndex >= asset.materials.size()) return false;
                return asset.materials[primitive.materialIndex].name == name;
            });
    };
    Check(hasPrimitiveUsingMaterial(mobile, "BlackIron") &&
              hasPrimitiveUsingMaterial(mobile, "FlameCore"),
          "Mobile retains the lantern cage and flame primitives");

    // Move LanternGlass to another material index while keeping each primitive's
    // material identity. Selection must follow the named physical material.
    StaticMeshAsset reordered = source;
    std::vector<std::size_t> newToOld(reordered.materials.size());
    for (std::size_t i = 0u; i < newToOld.size(); ++i) newToOld[i] = i;
    if (glassIndex == 0u)
        std::rotate(newToOld.begin(), newToOld.begin() + 1, newToOld.end());
    else
        std::rotate(newToOld.begin(), newToOld.begin() + static_cast<std::ptrdiff_t>(glassIndex),
                    newToOld.begin() + static_cast<std::ptrdiff_t>(glassIndex + 1u));
    std::vector<std::size_t> oldToNew(newToOld.size());
    std::vector<horde::scene::assets::StaticMaterial> reorderedMaterials;
    reorderedMaterials.reserve(newToOld.size());
    for (std::size_t newIndex = 0u; newIndex < newToOld.size(); ++newIndex)
    {
        oldToNew[newToOld[newIndex]] = newIndex;
        reorderedMaterials.push_back(source.materials[newToOld[newIndex]]);
    }
    reordered.materials = std::move(reorderedMaterials);
    for (auto& primitive : reordered.primitives)
        primitive.materialIndex = static_cast<std::uint32_t>(oldToNew[primitive.materialIndex]);
    const std::size_t reorderedGlassIndex = glassMaterialIndex(reordered);
    std::vector<horde::scene::assets::StaticPrimitiveRecord> expectedReorderedPrimitives;
    for (const auto& primitive : source.primitives)
    {
        if (primitive.materialIndex == glassIndex) continue;
        auto expected = primitive;
        expected.materialIndex = static_cast<std::uint32_t>(oldToNew[primitive.materialIndex]);
        expectedReorderedPrimitives.push_back(expected);
    }
    diagnostic.clear();
    Check(SelectLanternGeometryForQuality(reordered, DielectricQuality::Mobile, diagnostic) &&
              reordered.primitives.size() == expectedReorderedPrimitives.size() &&
              std::equal(reordered.primitives.begin(), reordered.primitives.end(),
                         expectedReorderedPrimitives.begin(), samePrimitive) &&
              hasOnlyValidPrimitiveReferences(reordered) &&
              std::none_of(reordered.primitives.begin(), reordered.primitives.end(),
                  [&reordered](const auto& primitive) {
                      if (primitive.materialIndex >= reordered.materials.size()) return false;
                      return reordered.materials[primitive.materialIndex].name == "LanternGlass";
                  }) &&
              reorderedGlassIndex != glassIndex,
          std::string("Mobile profile follows LanternGlass by name after material reordering: ") + diagnostic);

    const auto expectRejectedUnchanged = [&](StaticMeshAsset candidate, DielectricQuality quality,
                                              std::string_view label, bool glassEnabled = true) {
        const StaticMeshAsset before = candidate;
        diagnostic.clear();
        const bool selected = SelectLanternGeometryForQuality(candidate, quality, diagnostic, glassEnabled);
        Check(!selected && !diagnostic.empty() && sameAsset(candidate, before), label);
    };
    StaticMeshAsset missingMaterial = source;
    std::erase_if(missingMaterial.materials,
        [](const auto& material) { return material.name == "LanternGlass"; });
    expectRejectedUnchanged(std::move(missingMaterial), DielectricQuality::Mobile,
                            "missing LanternGlass fails closed without mutation");
    StaticMeshAsset offMissingMaterial = source;
    std::erase_if(offMissingMaterial.materials,
        [](const auto& material) { return material.name == "LanternGlass"; });
    expectRejectedUnchanged(std::move(offMissingMaterial), DielectricQuality::High,
                            "High Off rejects malformed pane identity without mutating unrelated geometry", false);

    StaticMeshAsset duplicateMaterial = source;
    duplicateMaterial.materials.push_back(*std::find_if(source.materials.begin(), source.materials.end(),
        [](const auto& material) { return material.name == "LanternGlass"; }));
    expectRejectedUnchanged(std::move(duplicateMaterial), DielectricQuality::Mobile,
                            "duplicate LanternGlass fails closed without mutation");

    StaticMeshAsset nonphysicalMaterial = source;
    auto& glass = nonphysicalMaterial.materials[glassIndex];
    glass.transmissionFactor = 0.0f;
    expectRejectedUnchanged(std::move(nonphysicalMaterial), DielectricQuality::Mobile,
                            "zero-transmission LanternGlass fails closed without mutation");

    StaticMeshAsset unflaggedMaterial = source;
    unflaggedMaterial.materials[glassIndex].flags &=
        ~static_cast<std::uint32_t>(RtMaterialFlag::Transmission);
    expectRejectedUnchanged(std::move(unflaggedMaterial), DielectricQuality::Mobile,
                            "LanternGlass without the transmission flag fails closed without mutation");

    StaticMeshAsset invalidReference = source;
    invalidReference.primitives.front().materialIndex =
        static_cast<std::uint32_t>(invalidReference.materials.size());
    expectRejectedUnchanged(std::move(invalidReference), DielectricQuality::Mobile,
                            "invalid primitive material reference fails closed without mutation");

    StaticMeshAsset noPanes = source;
    std::erase_if(noPanes.primitives,
        [glassIndex](const auto& primitive) { return primitive.materialIndex == glassIndex; });
    expectRejectedUnchanged(std::move(noPanes), DielectricQuality::Mobile,
                            "lantern without pane primitives fails closed without mutation");

    StaticMeshAsset allPanes = source;
    std::erase_if(allPanes.primitives,
        [glassIndex](const auto& primitive) { return primitive.materialIndex != glassIndex; });
    expectRejectedUnchanged(std::move(allPanes), DielectricQuality::Mobile,
                            "lantern containing only panes fails closed without mutation");

    expectRejectedUnchanged(source, static_cast<DielectricQuality>(255u),
                            "invalid quality fails closed without mutation");
    expectRejectedUnchanged(source, static_cast<DielectricQuality>(255u),
                            "Glass Off cannot bypass the compiled quality validity check", false);

    if (mobile.primitives.size() == expectedPrimitives.size() &&
        hasOnlyValidPrimitiveReferences(mobile))
    {
        RtStaticMeshSlot slot;
        const StaticRtAssetRegistration registration{0u, 1u, 0u, 0u, &mobile};
        diagnostic.clear();
        Check(slot.Initialize(std::array<StaticRtAssetRegistration, 1u>{{registration}}, diagnostic),
              std::string("Mobile lantern registers in the static RT mesh slot: ") + diagnostic);
        const auto& instance = slot.InstanceMetadata()[0u];
        const auto& primitiveMetadata = slot.PrimitiveMetadata();
        const auto& vertexCounts = slot.PrimitiveVertexCounts();
        const auto& slotIndices = slot.Indices();
        bool metadataMatches = instance.primitiveCount == mobile.primitives.size() &&
            instance.primitiveBase + instance.primitiveCount <= primitiveMetadata.size() &&
            primitiveMetadata.size() == vertexCounts.size();
        for (std::size_t i = 0u; metadataMatches && i < mobile.primitives.size(); ++i)
        {
            const auto& sourcePrimitive = mobile.primitives[i];
            const auto& packedPrimitive = primitiveMetadata[instance.primitiveBase + i];
            const auto& sourceMaterial = mobile.materials[sourcePrimitive.materialIndex];
            metadataMatches = packedPrimitive.indexCount == sourcePrimitive.indexCount &&
                packedPrimitive.indexOffset == sourcePrimitive.indexOffset &&
                packedPrimitive.materialIndex == sourcePrimitive.materialIndex &&
                packedPrimitive.vertexOffset == sourcePrimitive.vertexOffset &&
                packedPrimitive.materialIndex < slot.Materials().size() &&
                slot.Materials()[packedPrimitive.materialIndex].baseColorFactor ==
                    sourceMaterial.baseColorFactor &&
                slot.Materials()[packedPrimitive.materialIndex].emissiveFactorStrength ==
                    std::array<float, 4u>{{sourceMaterial.emissiveFactor[0],
                        sourceMaterial.emissiveFactor[1], sourceMaterial.emissiveFactor[2],
                        sourceMaterial.emissiveStrength}} &&
                slot.Materials()[packedPrimitive.materialIndex].metallicRoughnessOcclusionTransmission ==
                    std::array<float, 4u>{{sourceMaterial.metallicFactor, sourceMaterial.roughnessFactor,
                        sourceMaterial.occlusionStrength, sourceMaterial.transmissionFactor}} &&
                slot.Materials()[packedPrimitive.materialIndex].iorThicknessAttenuationDistance ==
                    std::array<float, 4u>{{sourceMaterial.ior, sourceMaterial.thicknessFactor,
                        sourceMaterial.attenuationDistance, sourceMaterial.numericalSpawnMinimumWidth}} &&
                slot.Materials()[packedPrimitive.materialIndex].attenuationColor ==
                    std::array<float, 4u>{{sourceMaterial.attenuationColor[0],
                        sourceMaterial.attenuationColor[1], sourceMaterial.attenuationColor[2],
                        sourceMaterial.numericalSpawnGeometryError}} &&
                (slot.Materials()[packedPrimitive.materialIndex].materialFlags[0] & sourceMaterial.flags) ==
                    sourceMaterial.flags &&
                static_cast<std::size_t>(packedPrimitive.indexOffset) + packedPrimitive.indexCount <=
                    slotIndices.size();
            for (std::size_t index = packedPrimitive.indexOffset;
                 metadataMatches && index < static_cast<std::size_t>(packedPrimitive.indexOffset) +
                                         packedPrimitive.indexCount; ++index)
                metadataMatches = slotIndices[index] < vertexCounts[instance.primitiveBase + i];
        }
        Check(metadataMatches,
              "static-slot geometry count/material/index metadata agrees and retained local indices fit each advertised vertex span");
    }
}

void TestRuntimeOfflineDielectricComponentParity()
{
    using horde::scene::assets::AssetManifest;
    AssetManifest manifest;
    AssetManifest centimetreManifest;
    AssetManifest tenMetreManifest;
    horde::scene::assets::StaticMeshAsset asset;
    std::string diagnostic;
    const std::filesystem::path fixtureRoot =
        kFixtureRoot.parent_path() / "dielectric-topology";
    Check(horde::scene::assets::AssetManifest::Load(
              fixtureRoot / "asset.manifest.json",
              manifest, diagnostic),
          std::string("dielectric topology parity manifest loads: ") + diagnostic);
    diagnostic.clear();
    Check(AssetManifest::Load(fixtureRoot / "centimetre-units.manifest.json",
                              centimetreManifest, diagnostic),
          std::string("centimetre topology parity manifest loads: ") + diagnostic);
    diagnostic.clear();
    Check(AssetManifest::Load(fixtureRoot / "ten-metre-units.manifest.json",
                              tenMetreManifest, diagnostic),
          std::string("ten-metre topology parity manifest loads: ") + diagnostic);

    const auto expectPass = [&](std::string_view name, const AssetManifest& selectedManifest) {
        diagnostic.clear();
        const bool loaded = horde::scene::assets::StaticMeshAsset::Load(
            fixtureRoot / name, selectedManifest, asset, diagnostic);
        Check(loaded,
              std::string("runtime/offline parity fixture must pass: ") +
                  std::string(name) + ": " + diagnostic);
    };
    const auto expectDefaultPass = [&](std::string_view name) {
        expectPass(name, manifest);
    };
    expectDefaultPass("closed-dielectric-lod0.runtime.glb");
    expectDefaultPass("split-shell-dielectric-lod0.runtime.glb");
    expectDefaultPass("disconnected-shells-dielectric-lod0.runtime.glb");
    expectDefaultPass("valid-transformed-dielectric-lod0.runtime.glb");
    expectDefaultPass("millimetre-dielectric-lod0.runtime.glb");
    expectPass("non-unit-min-seam-dielectric-lod0.runtime.glb", centimetreManifest);
    expectPass("non-unit-min-seam-reordered-dielectric-lod0.runtime.glb", centimetreManifest);
    expectPass("non-unit-min-scale-seam-dielectric-lod0.runtime.glb", centimetreManifest);
    expectPass("non-unit-max-disconnected-dielectric-lod0.runtime.glb", tenMetreManifest);
    expectDefaultPass("large-trs-matrix-seam-dielectric-lod0.runtime.glb");
    Check(asset.nodeTransforms.size() == 4u &&
              asset.nodeTransforms[1].world == asset.nodeTransforms[3].world,
          "cgltf-equivalent parent/child TRS and matrix paths produce bit-identical runtime worlds");
    expectDefaultPass("weld-domain-upper-inside-dielectric-lod0.runtime.glb");
    expectDefaultPass("weld-domain-lower-inside-dielectric-lod0.runtime.glb");

    ExpectAssetFailureContains(
        fixtureRoot / "open-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 1",
         "node 'GenericDielectricFixture' primitive 0", "boundary edge"});
    ExpectAssetFailureContains(
        fixtureRoot / "non-manifold-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 1",
         "node 'GenericDielectricFixture' primitive 0", "referenced more than twice"});
    ExpectAssetFailureContains(
        fixtureRoot / "inward-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 1",
         "node 'GenericDielectricFixture' primitive 0", "inward-wound"});
    ExpectAssetFailureContains(
        fixtureRoot / "single-face-flipped-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 1",
         "node 'GenericDielectricFixture' primitive 0", "used once in each direction"});
    ExpectAssetFailureContains(
        fixtureRoot / "mixed-orientation-shells-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 2",
         "node 'SmallInwardShell' primitive 1", "inward-wound"});
    ExpectAssetFailureContains(
        fixtureRoot / "split-flipped-face-dielectric-lod0.runtime.glb", manifest,
        {"material 'GenericClosedGlass' component 1",
         "node 'SplitFlippedA' primitive 0", "node 'SplitFlippedB' primitive 1",
         "used once in each direction"});
    ExpectAssetFailureContains(
        fixtureRoot / "non-unit-min-diagonal-dielectric-lod0.runtime.glb",
        centimetreManifest,
        {"material 'GenericClosedGlass' component 2", "boundary edge"});
    ExpectAssetFailureContains(
        fixtureRoot / "non-unit-max-scale-seam-dielectric-lod0.runtime.glb",
        tenMetreManifest,
        {"material 'GenericClosedGlass' component 2", "boundary edge"});
    ExpectAssetFailureContains(
        fixtureRoot / "mixed-orientation-shells-reordered-dielectric-lod0.runtime.glb",
        manifest,
        {"material 'GenericClosedGlass' component 2", "SmallInwardShell",
         "inward-wound"});
    for (const std::string_view name : {
             "position-nan-dielectric-lod0.runtime.glb",
             "position-positive-infinity-dielectric-lod0.runtime.glb",
             "position-negative-infinity-dielectric-lod0.runtime.glb",
             "weld-domain-upper-at-dielectric-lod0.runtime.glb",
             "weld-domain-upper-outside-dielectric-lod0.runtime.glb",
             "weld-domain-lower-at-dielectric-lod0.runtime.glb",
             "weld-domain-lower-outside-dielectric-lod0.runtime.glb"})
    {
        ExpectAssetFailureContains(
            fixtureRoot / name, manifest,
            {"material 'GenericClosedGlass'", "node 'GenericDielectricFixture'",
             "primitive 0", "finite deterministic dielectric weld domain"});
    }
    ExpectAssetFailure(
        fixtureRoot / "negative-scale-dielectric-lod0.runtime.glb", manifest,
        "Static GLB node 'GenericDielectricFixture' has a negative-determinant transform; bake the reflection and reverse triangle winding/normals before runtime import.");

    AssetManifest rejectedManifest;
    diagnostic.clear();
    Check(!AssetManifest::Load(fixtureRoot / "zero-units.manifest.json",
                               rejectedManifest, diagnostic) &&
              diagnostic == "Asset manifest metresPerUnit must be finite and greater than zero.",
          "runtime rejects zero metresPerUnit before dielectric topology validation");
    diagnostic.clear();
    Check(!AssetManifest::Load(fixtureRoot / "nonfinite-float-units.manifest.json",
                               rejectedManifest, diagnostic) &&
              diagnostic == "Asset manifest metresPerUnit must be finite and greater than zero.",
          "runtime rejects metresPerUnit outside the finite float range before dielectric topology validation");
    diagnostic.clear();
    Check(!AssetManifest::Load(fixtureRoot / "underflow-float-units.manifest.json",
                               rejectedManifest, diagnostic) &&
              diagnostic == "Asset manifest metresPerUnit must be finite and greater than zero.",
          "runtime rejects positive metresPerUnit that underflows to float32 zero");
    diagnostic.clear();
    Check(!AssetManifest::Load(fixtureRoot / "nan-units.manifest.json",
                               rejectedManifest, diagnostic) &&
              diagnostic == "Asset manifest JSON is invalid.",
          "runtime rejects non-JSON NaN metresPerUnit before schema conversion");
}

void TestExactDielectricWeldCellDomain()
{
    const std::filesystem::path fixture =
        kFixtureRoot.parent_path() / "dielectric-topology" /
        "weld-cell-domain-cases.txt";
    std::ifstream input(fixture);
    Check(static_cast<bool>(input), "exact weld-cell domain case file opens");
    std::string line;
    while (std::getline(input, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        std::string name;
        std::string hexadecimal;
        std::string expectedText;
        fields >> name >> hexadecimal >> expectedText;
        std::size_t parsed = 0u;
        const double scaled = std::stod(hexadecimal, &parsed);
        Check(parsed == hexadecimal.size(), name + ": exact hexadecimal value parses");
        std::int64_t coordinate = 0;
        const bool accepted =
            horde::scene::assets::detail::DielectricWeldCellCoordinate(
                scaled, coordinate);
        const bool expected = expectedText == "true";
        Check(accepted == expected,
              name + ": exact exclusive +/-2^63 weld-cell acceptance matches");
        if (accepted)
        {
            Check(coordinate == static_cast<std::int64_t>(std::floor(scaled)),
                  name + ": accepted coordinate retains floor semantics");
        }
    }
}

void TestTombDressingCandidates()
{
    using namespace horde::scene::assets;
    struct Candidate { const char* id; std::size_t triangles; std::size_t primitives; const char* material; };
    constexpr Candidate candidates[] = {
        {"tomb-niche-rect", 1188u, 10u, "MedievalWall02"},
        {"tomb-niche-arched", 1280u, 16u, "MedievalWall02"},
    };
    // Only the original niche family is selected from this directory. Bones and
    // funerary props use the recovered T02/T03 roster tested below. Unselected
    // local replacement experiments must never become required test inputs.
    for (const Candidate& candidate : candidates)
    {
        const auto directory = std::filesystem::path(HORDE_RT_TOMB_DRESSING_ROOT) / candidate.id;
        AssetManifest manifest;
        StaticMeshAsset asset;
        std::string diagnostic;
        const bool manifestLoaded = AssetManifest::Load(
            directory / "asset.manifest.json", manifest, diagnostic);
        Check(manifestLoaded, std::string(candidate.id) + " candidate manifest loads: " + diagnostic);
        if (!manifestLoaded) continue;
        const bool loaded = StaticMeshAsset::Load(
            directory / (std::string(candidate.id) + "-lod0.runtime.glb"),
            manifest, asset, diagnostic);
        Check(loaded, std::string(candidate.id) + " imports through the production static GLB loader: " + diagnostic);
        if (!loaded) continue;
        Check(asset.indices.size() == candidate.triangles * 3u,
              std::string(candidate.id) + " imported triangle count matches its author receipt");
        Check(asset.primitives.size() >= candidate.primitives,
              std::string(candidate.id) + " retains separate authored geometry primitives");
        Check(std::any_of(asset.materials.begin(), asset.materials.end(), [&](const StaticMaterial& material) {
                  return material.name == candidate.material;
              }), std::string(candidate.id) + " retains its intended ordinary static PBR material family");
        Check(asset.materials.size() == 1u,
              std::string(candidate.id) + " retains only its declared PBR material families");
        Check(std::all_of(asset.materials.begin(), asset.materials.end(), [](const StaticMaterial& material) {
                  return material.baseColorTexture < 0 && material.normalTexture < 0 &&
                         material.ormTexture < 0 && material.emissiveTexture < 0 &&
                         material.metallicFactor == 0.0f && material.transmissionFactor == 0.0f &&
                         material.emissiveFactor == std::array<float, 3u>{};
              }), std::string(candidate.id) + " is texture-free, opaque, nonmetal and nonemissive");
        Check(std::all_of(asset.vertices.begin(), asset.vertices.end(), [](const StaticRtVertex& vertex) {
                  return std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]) &&
                         std::isfinite(vertex.position[2]);
              }), std::string(candidate.id) + " imported vertices are finite");
        if (std::string_view(candidate.id).starts_with("tomb-niche-"))
            Check(asset.primitives.size() >= 10u && asset.indices.size() > 1000u,
                  std::string(candidate.id) + " contains deep modular wall geometry instead of a dark quad");
    }
}

void TestJointPresentationAssetCandidates(const std::filesystem::path& temporaryRoot)
{
    using namespace horde::scene::assets;
    const auto runtimeRoot = kDielectricFixtureRoot.parent_path();
    const auto sourceRoot = runtimeRoot.parent_path() / "source";
    struct Candidate
    {
        const char* id;
        std::size_t vertices;
        std::size_t triangles;
    };
    const Candidate candidates[] = {
        {"attack-warning-ring-v1", 32u, 32u},
        {"healing-flask-v1", 242u, 384u},
    };
    for (const auto& candidate : candidates)
    {
        const std::string label = candidate.id;
        const bool isRing = label == "attack-warning-ring-v1";
        const auto directory = runtimeRoot / candidate.id;
        const auto glb = directory / (label + ".runtime.glb");
        AssetManifest manifest;
        StaticMeshAsset asset;
        std::string diagnostic;
        const bool manifestLoaded = AssetManifest::Load(directory / "asset.manifest.json", manifest, diagnostic);
        Check(manifestLoaded, label + " standard manifest loads: " + diagnostic);
        if (!manifestLoaded) continue;
        Check(manifest.assetName == label && manifest.metresPerUnit == 1.0f &&
                  manifest.budgets.maxVertices == candidate.vertices &&
                  manifest.budgets.maxIndices == candidate.triangles * 3u &&
                  manifest.budgets.maxPrimitives == 1u && manifest.budgets.maxMaterials == 1u &&
                  manifest.budgets.maxTextureLayersPerKind == 1u &&
                  manifest.lods.size() == 1u && manifest.lods[0].maxTriangles == candidate.triangles &&
                  manifest.materialOverrides.empty(),
              label + " manifest pins measured geometry and ordinary shared PBR intake");
        const bool loaded = StaticMeshAsset::Load(glb, manifest, asset, diagnostic);
        Check(loaded, label + " actual native StaticMeshAsset loader accepts candidate: " + diagnostic);
        if (!loaded) continue;
        Check(asset.vertices.size() == candidate.vertices && asset.indices.size() == candidate.triangles * 3u &&
                  asset.primitives.size() == 1u && asset.materials.size() == 1u,
              label + " native counts match the bounded candidate");
        if (asset.materials.size() != 1u || asset.primitives.size() != 1u ||
            asset.vertices.size() != candidate.vertices || asset.indices.size() != candidate.triangles * 3u)
            continue;
        GltfDocument candidateDocument;
        const bool candidateParsed = GltfDocument::Load(glb, candidateDocument, diagnostic);
        Check(candidateParsed, label + " candidate document parses: " + diagnostic);
        if (!candidateParsed) continue;
        Check(candidateDocument.Data()->textures_count == 0u && candidateDocument.Data()->images_count == 0u &&
                  candidateDocument.Data()->lights_count == 0u && candidateDocument.Data()->animations_count == 0u &&
                  candidateDocument.Data()->skins_count == 0u,
              label + " contains no texture, image, light, skin or animation payload");
        const auto& material = asset.materials[0];
        Check(material.baseColorTexture == -1 && material.normalTexture == -1 &&
                  material.ormTexture == -1 && material.emissiveTexture == -1 &&
                  material.transmissionFactor == 0.0f && (material.flags & (4u | 512u)) == 0u,
              label + " retains texture-free opaque PBR with no dielectric route");
        Check(std::all_of(asset.vertices.begin(), asset.vertices.end(), [](const StaticRtVertex& vertex) {
                  return std::all_of(vertex.position.begin(), vertex.position.end(), [](float v) { return std::isfinite(v); }) &&
                         std::all_of(vertex.normal.begin(), vertex.normal.end(), [](float v) { return std::isfinite(v); }) &&
                         std::all_of(vertex.tangent.begin(), vertex.tangent.end(), [](float v) { return std::isfinite(v); }) &&
                         std::isfinite(vertex.uv0[0]) && std::isfinite(vertex.uv0[1]) &&
                         vertex.uv0[0] >= 0.0f && vertex.uv0[0] <= 1.0f &&
                         vertex.uv0[1] >= 0.0f && vertex.uv0[1] <= 1.0f;
              }), label + " imports finite geometry, fallback tangents and unit-range UV0");

        const auto missing = temporaryRoot / (label + "-missing.glb");
        ExpectAssetFailure(missing, manifest, "Could not read static GLB: " + missing.string());
        auto corruptBytes = ReadBytes(glb);
        Check(!corruptBytes.empty(), label + " candidate bytes are available for a corruption fixture");
        if (!corruptBytes.empty())
        {
            corruptBytes.pop_back();
            const auto corrupt = temporaryRoot / (label + "-truncated.glb");
            WriteBytes(corrupt, corruptBytes);
            ExpectAssetFailure(corrupt, manifest, "Static GLB chunks are malformed or truncated.");
        }
        auto tooSmall = manifest;
        --tooSmall.budgets.maxVertices;
        ExpectAssetFailure(glb, tooSmall, "Static GLB exceeds manifest maxVertices capacity.");
        const auto missingManifest = temporaryRoot / (label + "-missing.manifest.json");
        ExpectManifestFailure(missingManifest, "Could not read asset manifest: " + missingManifest.string());
        const auto corruptManifest = temporaryRoot / (label + "-corrupt.manifest.json");
        WriteText(corruptManifest, "{");
        ExpectManifestFailure(corruptManifest, "Asset manifest JSON is invalid.");

        if (isRing)
        {
            Check(ReadBytes(glb) == ReadBytes(sourceRoot / label / (label + ".glb")),
                  "annulus runtime is byte-identical to its original project-authored source");
            Check(manifest.requiredSockets.empty() && asset.sockets.empty() && asset.nodeTransforms.size() == 1u,
                  "annulus has one ordinary mesh node and no socket/light node");
            Check(material.name == "AttackWarningAmber" && (material.flags & 1u) != 0u &&
                      material.baseColorFactor == std::array<float, 4u>{{0.72f, 0.09f, 0.015f, 1.0f}} &&
                      material.emissiveFactor == std::array<float, 3u>{{1.0f, 0.16f, 0.015f}} &&
                      material.emissiveStrength == 1.0f && material.metallicFactor == 0.0f &&
                      material.roughnessFactor == 1.0f,
                  "annulus constant amber emission and double-sided flag survive native material conversion");
            Check(asset.bounds.minimum == std::array<float, 3u>{{-1.0f, -1.0f, 0.0f}} &&
                      asset.bounds.maximum == std::array<float, 3u>{{1.0f, 1.0f, 0.0f}},
                  "annulus imports in local XY without adding thickness or changing unit bounds");
            bool radiiAndNormals = true;
            for (std::size_t i = 0u; i < asset.vertices.size(); ++i)
            {
                const auto& vertex = asset.vertices[i];
                radiiAndNormals = radiiAndNormals && vertex.position[2] == 0.0f &&
                    NearlyEqual(std::hypot(vertex.position[0], vertex.position[1]), i % 2u == 0u ? 0.88f : 1.0f) &&
                    vertex.normal == std::array<float, 4u>{{0.0f, 0.0f, 1.0f, 0.0f}};
            }
            Check(radiiAndNormals, "annulus retains 16 inner/outer vertex pairs with +Z normals");
            bool positiveWinding = true;
            for (std::size_t i = 0u; i < asset.indices.size(); i += 3u)
            {
                const auto a = asset.vertices[asset.indices[i]].position;
                const auto b = asset.vertices[asset.indices[i + 1u]].position;
                const auto c = asset.vertices[asset.indices[i + 2u]].position;
                positiveWinding = positiveWinding &&
                    (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0.0f;
            }
            Check(positiveWinding, "all native annulus triangles wind toward the authored +Z normal");
            continue;
        }

        const auto original = sourceRoot / "healing-flask-neck-fit-r2/healing-flask-neck-fit-r2.glb";
        Check(ReadBytes(original).size() == 9292u, "owned flask r2 source retains its exact byte count");
        ExpectAssetFailure(original, manifest, "Static GLB primitive 0 is missing TEXCOORD_0.");
        Check(manifest.requiredSockets == std::vector<std::string>{"Grip"} &&
                  asset.sockets.size() == 1u && asset.sockets[0].name == "Grip" &&
                  asset.sockets[0].world == std::array<float, 16u>{{
                      1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0.065f, 0, 1}},
              "flask preserves exact case-sensitive Grip and its source transform");
        Check(material.name == "HealingFlaskPewter" && (material.flags & 1u) == 0u &&
                  material.baseColorFactor == std::array<float, 4u>{{0.28f, 0.25f, 0.19f, 1.0f}} &&
                  material.emissiveFactor == std::array<float, 3u>{{0, 0, 0}} &&
                  material.metallicFactor == 0.8f && material.roughnessFactor == 0.43f,
              "flask preserves the source opaque pewter PBR factors");
        GltfDocument sourceDocument;
        const bool sourceParsed = GltfDocument::Load(original, sourceDocument, diagnostic);
        Check(sourceParsed, "owned source flask parses through native cgltf: " + diagnostic);
        if (!sourceParsed) continue;
        const auto& source = *sourceDocument.Data();
        const auto& runtime = *candidateDocument.Data();
        const bool expectedLayout = source.meshes_count == 1u && source.meshes[0].primitives_count == 1u &&
            source.buffer_views_count == 3u && source.accessors_count == 3u &&
            runtime.buffer_views_count == 4u && runtime.accessors_count == 4u;
        Check(expectedLayout, "flask derivative appends exactly one UV0 view/accessor");
        if (!expectedLayout) continue;
        bool preservedViews = true;
        for (std::size_t i = 0u; i < source.buffer_views_count; ++i)
        {
            const auto& before = source.buffer_views[i];
            const auto& after = runtime.buffer_views[i];
            const auto* beforeData = cgltf_buffer_view_data(&before);
            const auto* afterData = cgltf_buffer_view_data(&after);
            preservedViews = preservedViews && before.offset == after.offset && before.size == after.size &&
                beforeData != nullptr && afterData != nullptr &&
                std::memcmp(beforeData, afterData, before.size) == 0;
        }
        Check(preservedViews, "UV-only flask preserves every existing source buffer-view byte and offset");
        const auto& primitive = source.meshes[0].primitives[0];
        const cgltf_accessor* positions = nullptr;
        const cgltf_accessor* normals = nullptr;
        for (std::size_t i = 0u; i < primitive.attributes_count; ++i)
        {
            if (primitive.attributes[i].type == cgltf_attribute_type_position) positions = primitive.attributes[i].data;
            if (primitive.attributes[i].type == cgltf_attribute_type_normal) normals = primitive.attributes[i].data;
        }
        Check(positions != nullptr && normals != nullptr && positions->count == asset.vertices.size() &&
                  normals->count == asset.vertices.size() && primitive.indices != nullptr &&
                  primitive.indices->count == asset.indices.size(),
              "flask source exposes the preserved POSITION/NORMAL/index layout");
        if (positions == nullptr || normals == nullptr || primitive.indices == nullptr ||
            positions->count != asset.vertices.size() || normals->count != asset.vertices.size() ||
            primitive.indices->count != asset.indices.size()) continue;
        bool preservedGeometry = true;
        for (std::size_t i = 0u; i < asset.vertices.size(); ++i)
        {
            std::array<float, 3u> position{}, normal{};
            preservedGeometry = preservedGeometry && cgltf_accessor_read_float(positions, i, position.data(), 3u) &&
                cgltf_accessor_read_float(normals, i, normal.data(), 3u);
            for (std::size_t axis = 0u; axis < 3u; ++axis)
                preservedGeometry = preservedGeometry && position[axis] == asset.vertices[i].position[axis] &&
                    NearlyEqual(normal[axis], asset.vertices[i].normal[axis], 0.000001f);
        }
        for (std::size_t i = 0u; i < asset.indices.size(); ++i)
            preservedGeometry = preservedGeometry && cgltf_accessor_read_index(primitive.indices, i) == asset.indices[i];
        Check(preservedGeometry, "native flask positions, normals and every triangle preserve the source geometry");
    }
}

void TestPreparedFunerarySourceAssets(const std::filesystem::path& temporaryRoot)
{
    using namespace horde::scene::assets;
    const std::filesystem::path repositoryRoot =
        kFixtureRoot.parent_path().parent_path().parent_path();
    const std::filesystem::path sourceRoot = repositoryRoot / "assets/source/beyond_the_tomb/funerary";
    const std::filesystem::path t02Root = sourceRoot / "t02-skeletal-source-v1";
    const std::filesystem::path t03Root = sourceRoot / "t03-v01";
    const std::filesystem::path runtimeRoot = repositoryRoot /
        "assets/models/world/runtime/prepared-funerary-v01/t02-native-import-candidates";
    const auto manifestPath = temporaryRoot / "prepared-funerary-import-probe.manifest.json";
    WriteText(manifestPath,
        R"({
            "schema": 1,
            "asset": "prepared-funerary-import-probe",
            "metresPerUnit": 1.0,
            "coordinateSystem": { "up": "+Y", "forward": "+Z" },
            "budgets": {
                "maxVertices": 1000000,
                "maxIndices": 3000000,
                "maxPrimitives": 128,
                "maxMaterials": 32,
                "maxTextureLayersPerKind": 18
            },
            "lods": [{ "name": "lod0", "maxTriangles": 100000 }],
            "requiredSockets": [],
            "runtimeTextureProfile": {
                "android": "astc", "windows": "rgba8", "mipmapped": true
            },
            "materialOverrides": []
        })");
    AssetManifest manifest;
    std::string diagnostic;
    const bool manifestLoaded = AssetManifest::Load(manifestPath, manifest, diagnostic);
    Check(manifestLoaded, "prepared-source native-import probe manifest loads: " + diagnostic);
    if (!manifestLoaded) return;

    struct Candidate
    {
        const char* label;
        std::filesystem::path path;
        std::size_t triangles;
        bool expectNativeImport;
    };
    const Candidate candidates[] = {
        {"T02 skull/jaw source", t02Root / "meshes/skull_jaw.glb", 5564u, false},
        {"T02 femur source", t02Root / "meshes/femur.glb", 396u, false},
        {"T02 humerus source", t02Root / "meshes/humerus.glb", 304u, false},
        {"T02 skull/jaw UV candidate", runtimeRoot / "skull-jaw/tomb-skull-jaw-lod0.runtime.glb", 5564u, true},
        {"T02 femur UV candidate", runtimeRoot / "femur/tomb-femur-lod0.runtime.glb", 396u, true},
        {"T02 humerus UV candidate", runtimeRoot / "humerus/tomb-humerus-lod0.runtime.glb", 304u, true},
        {"T03 displaced lid", t03Root / "models/t03_displaced_lid.glb", 496u, true},
        {"T03 offering bowl", t03Root / "models/t03_offering_bowl.glb", 960u, true},
        {"T03 broken urn base", t03Root / "models/t03_urn_broken_base.glb", 1212u, true},
        {"T03 urn rim shard", t03Root / "models/t03_urn_rim_shard.glb", 800u, true},
        {"T03 candle stub 1", t03Root / "models/t03_candle_stub_1.glb", 664u, true},
        {"T03 candle stub 2", t03Root / "models/t03_candle_stub_2.glb", 664u, true},
        {"T03 candle stub 3", t03Root / "models/t03_candle_stub_3.glb", 664u, true},
    };
    for (const Candidate& candidate : candidates)
    {
        StaticMeshAsset asset;
        diagnostic.clear();
        const bool loaded = StaticMeshAsset::Load(candidate.path, manifest, asset, diagnostic);
        if (!candidate.expectNativeImport)
        {
            Check(!loaded && diagnostic.find("missing TEXCOORD_0") != std::string::npos,
                  std::string(candidate.label) + " confirms the texture-free source UV import gap: " + diagnostic);
            continue;
        }
        Check(loaded, std::string(candidate.label) + " imports through the production static GLB loader: " + diagnostic);
        if (!loaded) continue;
        Check(asset.indices.size() == candidate.triangles * 3u,
              std::string(candidate.label) + " native triangle count matches its prepared package evidence");
        Check(!asset.vertices.empty() && !asset.primitives.empty() && !asset.materials.empty(),
              std::string(candidate.label) + " imports geometry, primitives, and material slots");
        Check(std::all_of(asset.vertices.begin(), asset.vertices.end(), [](const StaticRtVertex& vertex) {
                  return std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]) &&
                         std::isfinite(vertex.position[2]);
              }), std::string(candidate.label) + " imports finite vertex positions");
    }
}

void TestChapterTerrainSupportIntake()
{
    using namespace horde::scene::assets;
    StaticMeshAsset mesh;
    mesh.materials.resize(2);
    mesh.materials[0].name="ChapterTrailDampSand";
    mesh.materials[1].name="ChapterBankStone";
    mesh.vertices.resize(6);
    const std::array<std::array<float,3>,6> points{{{{0,0,0}},{{0,0,1}},{{1,0,0}},
                                                 {{1,0,0}},{{0,0,1}},{{1,0,1}}}};
    for(std::size_t i=0;i<points.size();++i)for(std::size_t k=0;k<3;++k)mesh.vertices[i].position[k]=points[i][k];
    mesh.indices={0,1,2,0,1,2};
    mesh.primitives={{0,0,3,0,0},{3,3,3,1,0}};
    std::string diagnostic;
    const auto valid=horde::scene::PrepareChapterTerrainSurface(mesh,diagnostic);
    Check(valid&&valid->TriangleCount()==2&&valid->Query(.1f,.1f).walkable&&
          valid->Query(.9f,.9f).surface==horde::gameplay::simulation::SupportSurface::Stone,
          "terrain intake preserves local indices and material surface classification");
    auto invalid=mesh;invalid.indices[0]=3;
    Check(!horde::scene::PrepareChapterTerrainSurface(invalid,diagnostic),"terrain index cannot borrow another primitive's vertices");
    invalid=mesh;invalid.primitives[1].indexOffset=0;
    Check(!horde::scene::PrepareChapterTerrainSurface(invalid,diagnostic),"terrain primitive cannot overlap index ownership");
    invalid=mesh;invalid.materials[1].name="unadmitted";
    Check(!horde::scene::PrepareChapterTerrainSurface(invalid,diagnostic),"unknown terrain material rejected");
    invalid=mesh;invalid.primitives.pop_back();
    Check(!horde::scene::PrepareChapterTerrainSurface(invalid,diagnostic),"unowned terrain indices rejected");
}

int InspectTerrainSupport(const char* glb,const char* manifestPath,const char* stationsPath)
{
    using namespace horde::scene::assets;
    AssetManifest manifest;StaticMeshAsset asset;std::string diagnostic;
    if(!AssetManifest::Load(manifestPath,manifest,diagnostic)||!StaticMeshAsset::Load(glb,manifest,asset,diagnostic)) {
        std::cerr<<"Native terrain rejected: "<<diagnostic<<'\n';return 1;
    }
    const auto started=std::chrono::steady_clock::now();
    const auto surface=horde::scene::PrepareChapterTerrainSurface(asset,diagnostic);
    const auto prepared=std::chrono::steady_clock::now();
    if(!surface){std::cerr<<diagnostic<<'\n';return 1;}
    std::ifstream input(stationsPath);
    std::vector<std::array<float,3>> stations;
    std::string line;
    while(std::getline(input,line)) {
        std::istringstream row(line);std::array<float,3> p{};std::string extra;
        if(!(row>>p[0]>>p[1]>>p[2])||(row>>extra)) {std::cerr<<"Invalid route station row\n";return 1;}
        stations.push_back(p);
    }
    if(stations.size()<2||stations.size()>10000){std::cerr<<"Missing or unbounded route station fixture\n";return 1;}
    std::uint64_t queries=0,triangleTests=0,sweeps=0;
    for(std::size_t i=0;i<stations.size();++i) {
        const auto p=stations[i];const auto centre=surface->Query(p[0],p[1]);
        Check(centre.found&&centre.walkable&&std::abs(centre.worldY-p[2])<=.18f,"native terrain route disagrees with graded height");
        triangleTests+=centre.testedTriangles;++queries;
        for(int ring=0;ring<8;++ring) {
            const float angle=float(ring)*.785398163397f;
            const auto sample=surface->Query(p[0]+.24f*std::cos(angle),p[1]+.24f*std::sin(angle));
            Check(sample.found&&sample.walkable,"native terrain footprint is unsupported or steep");
            triangleTests+=sample.testedTriangles;++queries;
        }
        if(i) {
            const auto previous=stations[i-1];const auto previousSample=surface->Query(previous[0],previous[1]);
            Check(surface->GroundSweep(previous[0],previous[1],p[0],p[1],previousSample.worldY,.24f),
                  "native terrain forward sweep failed");
            Check(surface->GroundSweep(p[0],p[1],previous[0],previous[1],centre.worldY,.24f),
                  "native terrain reverse sweep failed");
            sweeps+=2;
        }
    }
    const auto finished=std::chrono::steady_clock::now();
    std::cout<<"Native terrain triangles="<<surface->TriangleCount()<<" retainedBytes="<<surface->RetainedBytes()
             <<" preparationMs="<<std::chrono::duration<double,std::milli>(prepared-started).count()
             <<" routeCheckMs="<<std::chrono::duration<double,std::milli>(finished-prepared).count()
             <<" queries="<<queries<<" triangleTests="<<triangleTests<<" sweeps="<<sweeps<<" failures="<<failures<<'\n';
    return failures?1:0;
}

} // namespace

int main(int argc, char** argv)
{
    executablePath = std::filesystem::absolute(argv[0]);
    if(argc==5&&std::string_view(argv[1])=="--inspect-terrain-support")
        return InspectTerrainSupport(argv[2],argv[3],argv[4]);
    // Read-only source-candidate intake uses the same native importer as the
    // normal fixture suite. A successful import is not runtime admission.
    if (argc == 4 && std::string_view(argv[1]) == "--inspect-candidate")
    {
        horde::scene::assets::AssetManifest manifest;
        horde::scene::assets::StaticMeshAsset asset;
        std::string diagnostic;
        if (!horde::scene::assets::AssetManifest::Load(argv[3], manifest, diagnostic) ||
            !horde::scene::assets::StaticMeshAsset::Load(argv[2], manifest, asset, diagnostic))
        {
            std::cerr << "Native candidate rejected: " << diagnostic << '\n';
            return 1;
        }
        std::cout << "Native candidate=" << std::filesystem::path(argv[2]).filename().string()
                  << " vertices=" << asset.vertices.size() << " triangles=" << asset.indices.size()/3
                  << " primitives=" << asset.primitives.size() << " materials=" << asset.materials.size()
                  << " bounds=";
        for(float coordinate:asset.bounds.minimum) std::cout << coordinate << ',';
        std::cout << " to ";
        for(float coordinate:asset.bounds.maximum) std::cout << coordinate << ',';
        std::cout << '\n';
        return 0;
    }
#if defined(_WIN32)
    const char* cyclicEnvironment = std::getenv("HORDE_TEST_CYCLIC_PATH");
    const char* manifestEnvironment = std::getenv("HORDE_TEST_CYCLIC_MANIFEST");
    if (cyclicEnvironment != nullptr && cyclicEnvironment[0] != '\0' &&
        manifestEnvironment != nullptr && manifestEnvironment[0] != '\0')
    {
        horde::scene::assets::AssetManifest manifest;
        horde::scene::assets::StaticMeshAsset asset;
        std::string diagnostic;
        if (!horde::scene::assets::AssetManifest::Load(
                manifestEnvironment, manifest, diagnostic)) return 3;
        const bool loaded = horde::scene::assets::StaticMeshAsset::Load(
            cyclicEnvironment, manifest, asset, diagnostic);
        return !loaded && IsSafeCyclicRejectionDiagnostic(diagnostic) ? 0 : 2;
    }
#endif
    if (argc == 4 && std::string_view(argv[1]) == "--probe-cyclic")
    {
        horde::scene::assets::AssetManifest manifest;
        horde::scene::assets::StaticMeshAsset asset;
        std::string diagnostic;
        if (!horde::scene::assets::AssetManifest::Load(argv[3], manifest, diagnostic)) return 3;
        const bool loaded = horde::scene::assets::StaticMeshAsset::Load(
            argv[2], manifest, asset, diagnostic);
        return !loaded && IsSafeCyclicRejectionDiagnostic(diagnostic) ? 0 : 2;
    }

    // A malformed intake command must never silently run the ordinary suite
    // and report success without inspecting the requested candidate.
    if (argc != 1)
    {
        std::cerr << "Expected no arguments, or --inspect-candidate <glb> <manifest>, "
                     "or --inspect-terrain-support <glb> <manifest> <stations>, "
                     "or --probe-cyclic <glb> <manifest>.\n";
        return 64;
    }
    const ScopedStaticGltfTestDirectory scopedTemporaryRoot;
    Check(scopedTemporaryRoot.Ready(),
          "process/config-unique static GLB temporary directory is safely created");
    if (!scopedTemporaryRoot.Ready()) return 1;
    const auto& temporaryRoot = scopedTemporaryRoot.Path();
    std::cout << "Static GLB temporary root="
              << temporaryRoot.filename().string() << '\n';

    TestManifestContract(temporaryRoot);
    TestAccessorRangeRejectsOverflow();
    TestCyclicNodeGraphIsRejectedBeforeTraversal(temporaryRoot);
    TestExactDielectricWeldCellDomain();
    TestPlayerSemanticManifestAndGeometry(temporaryRoot);
    TestSharedTextureSourceRouting();
    TestStaticPrimitiveRangeOwnership();
    TestSelectedGeometryPacking();
    TestBoundedImmutableMeshCopy();
    TestSparseImmutableTriangleOmissions();
    TestGeometryRolePartitioning();
    TestProductionDielectricFixture();
    TestLanternGeometryQualityProfile();
    TestRuntimeOfflineDielectricComponentParity();
    TestTombDressingCandidates();
    TestJointPresentationAssetCandidates(temporaryRoot);
    TestPreparedFunerarySourceAssets(temporaryRoot);
    TestChapterTerrainSupportIntake();

    horde::scene::assets::AssetManifest manifest;
    std::string diagnostic;
    if (!horde::scene::assets::AssetManifest::Load(
            kFixtureRoot / "valid.manifest.json", manifest, diagnostic))
    {
        std::cerr << "FAIL: fixture manifest failed before asset tests: " << diagnostic << '\n';
        ++failures;
    }
    else
    {
        TestAcceptedStaticGlbContract(manifest);
        TestMaterialBaseColorAuthoring(temporaryRoot, manifest);
        TestMaterialNormalAndTextureAuthoring(temporaryRoot, manifest);
        TestUnsupportedAlphaMaterialIsRejected(temporaryRoot, manifest);
        TestTransmissionDefaultThinWallSemantics(temporaryRoot, manifest);
        TestThickDielectricTopology(temporaryRoot, manifest);
        TestBakedNodeTransformAndUnitScale(temporaryRoot);
        TestExactLodSuffixSelection(temporaryRoot);
        TestMalformedAndUnsupportedGlbs(temporaryRoot, manifest);
        TestBudgetFailures(temporaryRoot, manifest);
    }

    if (failures != 0)
    {
        std::cerr << failures << " static glTF asset assertion(s) failed\n";
        return 1;
    }
    std::cout << "Static GLB asset contract passed\n";
    return 0;
}
