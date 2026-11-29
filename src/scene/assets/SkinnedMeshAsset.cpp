#include "scene/assets/SkinnedMeshAsset.h"
#include "scene/assets/SkinNormalTransport.h"
#include "scene/assets/StaticMeshAsset.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <string_view>
#include <utility>

namespace horde::scene
{
namespace
{

enum class JsonType { Null, Boolean, Number, String, Array, Object };

struct JsonValue
{
    JsonType type = JsonType::Null;
    double number = 0.0;
    std::string string;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue, std::less<>> object;

    const JsonValue* Find(std::string_view key) const
    {
        const auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
    std::uint32_t Uint() const { return static_cast<std::uint32_t>(number); }
    float Float() const { return static_cast<float>(number); }
};

class JsonParser
{
public:
    explicit JsonParser(std::string_view source) : cursor_(source.data()), end_(source.data() + source.size()) {}

    bool Parse(JsonValue& result, std::string& diagnostic)
    {
        SkipWhitespace();
        if (!ParseValue(result, diagnostic)) return false;
        SkipWhitespace();
        if (cursor_ != end_)
        {
            diagnostic = "Unexpected trailing data in skeleton GLB JSON.";
            return false;
        }
        return true;
    }

private:
    void SkipWhitespace()
    {
        while (cursor_ != end_ && (*cursor_ == ' ' || *cursor_ == '\n' || *cursor_ == '\r' || *cursor_ == '\t')) ++cursor_;
    }
    bool Consume(char expected)
    {
        SkipWhitespace();
        if (cursor_ == end_ || *cursor_ != expected) return false;
        ++cursor_;
        return true;
    }
    bool ParseString(std::string& out, std::string& diagnostic)
    {
        if (cursor_ == end_ || *cursor_++ != '"')
        {
            diagnostic = "Expected a JSON string in skeleton GLB.";
            return false;
        }
        while (cursor_ != end_ && *cursor_ != '"')
        {
            char character = *cursor_++;
            if (character != '\\')
            {
                out.push_back(character);
                continue;
            }
            if (cursor_ == end_)
            {
                diagnostic = "Unterminated escape in skeleton GLB JSON.";
                return false;
            }
            const char escaped = *cursor_++;
            switch (escaped)
            {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            default:
                diagnostic = "Unsupported escape in skeleton GLB JSON.";
                return false;
            }
        }
        if (cursor_ == end_)
        {
            diagnostic = "Unterminated string in skeleton GLB JSON.";
            return false;
        }
        ++cursor_;
        return true;
    }
    bool ParseValue(JsonValue& out, std::string& diagnostic)
    {
        SkipWhitespace();
        if (cursor_ == end_)
        {
            diagnostic = "Unexpected end of skeleton GLB JSON.";
            return false;
        }
        if (*cursor_ == '{')
        {
            out.type = JsonType::Object;
            ++cursor_;
            SkipWhitespace();
            if (cursor_ != end_ && *cursor_ == '}') { ++cursor_; return true; }
            while (true)
            {
                std::string key;
                if (!ParseString(key, diagnostic) || !Consume(':')) return false;
                JsonValue value;
                if (!ParseValue(value, diagnostic)) return false;
                out.object.emplace(std::move(key), std::move(value));
                SkipWhitespace();
                if (cursor_ != end_ && *cursor_ == '}') { ++cursor_; return true; }
                if (!Consume(',')) { diagnostic = "Expected comma in skeleton GLB JSON object."; return false; }
            }
        }
        if (*cursor_ == '[')
        {
            out.type = JsonType::Array;
            ++cursor_;
            SkipWhitespace();
            if (cursor_ != end_ && *cursor_ == ']') { ++cursor_; return true; }
            while (true)
            {
                JsonValue value;
                if (!ParseValue(value, diagnostic)) return false;
                out.array.push_back(std::move(value));
                SkipWhitespace();
                if (cursor_ != end_ && *cursor_ == ']') { ++cursor_; return true; }
                if (!Consume(',')) { diagnostic = "Expected comma in skeleton GLB JSON array."; return false; }
            }
        }
        if (*cursor_ == '"')
        {
            out.type = JsonType::String;
            return ParseString(out.string, diagnostic);
        }
        if (std::strncmp(cursor_, "true", 4u) == 0) { cursor_ += 4; out.type = JsonType::Boolean; out.number = 1.0; return true; }
        if (std::strncmp(cursor_, "false", 5u) == 0) { cursor_ += 5; out.type = JsonType::Boolean; return true; }
        if (std::strncmp(cursor_, "null", 4u) == 0) { cursor_ += 4; return true; }
        char* numberEnd = nullptr;
        out.number = std::strtod(cursor_, &numberEnd);
        if (numberEnd == cursor_)
        {
            diagnostic = "Invalid value in skeleton GLB JSON.";
            return false;
        }
        cursor_ = numberEnd;
        out.type = JsonType::Number;
        return true;
    }

    const char* cursor_;
    const char* end_;
};

struct Accessor
{
    std::size_t offset = 0u;
    std::size_t stride = 0u;
    std::size_t count = 0u;
    std::uint32_t componentType = 0u;
    std::uint32_t components = 0u;
};

std::uint32_t ComponentCount(const std::string& type)
{
    if (type == "SCALAR") return 1u;
    if (type == "VEC2") return 2u;
    if (type == "VEC3") return 3u;
    if (type == "VEC4") return 4u;
    if (type == "MAT4") return 16u;
    return 0u;
}

std::uint32_t ComponentSize(std::uint32_t type)
{
    switch (type)
    {
    case 5120u: case 5121u: return 1u;
    case 5122u: case 5123u: return 2u;
    case 5125u: case 5126u: return 4u;
    default: return 0u;
    }
}

bool GetArrayMember(const JsonValue& object, std::string_view key, const std::vector<JsonValue>*& result, std::string& diagnostic)
{
    const JsonValue* value = object.Find(key);
    if (value == nullptr || value->type != JsonType::Array)
    {
        diagnostic = "Skeleton GLB is missing array '" + std::string(key) + "'.";
        return false;
    }
    result = &value->array;
    return true;
}

bool ReadAccessor(const std::vector<JsonValue>& accessors,
                  const std::vector<JsonValue>& views,
                  std::uint32_t accessorIndex,
                  Accessor& result,
                  std::string& diagnostic)
{
    if (accessorIndex >= accessors.size())
    {
        diagnostic = "Skeleton GLB accessor index is invalid.";
        return false;
    }
    const JsonValue& accessor = accessors[accessorIndex];
    const JsonValue* viewIndex = accessor.Find("bufferView");
    const JsonValue* componentType = accessor.Find("componentType");
    const JsonValue* count = accessor.Find("count");
    const JsonValue* type = accessor.Find("type");
    if (viewIndex == nullptr || componentType == nullptr || count == nullptr || type == nullptr || type->type != JsonType::String || viewIndex->Uint() >= views.size())
    {
        diagnostic = "Skeleton GLB has an unsupported accessor.";
        return false;
    }
    const JsonValue& view = views[viewIndex->Uint()];
    const JsonValue* viewOffset = view.Find("byteOffset");
    const JsonValue* viewStride = view.Find("byteStride");
    const std::uint32_t components = ComponentCount(type->string);
    const std::uint32_t componentBytes = ComponentSize(componentType->Uint());
    if (components == 0u || componentBytes == 0u)
    {
        diagnostic = "Skeleton GLB uses an unsupported accessor type.";
        return false;
    }
    const JsonValue* accessorOffset = accessor.Find("byteOffset");
    result.offset = (viewOffset == nullptr ? 0u : viewOffset->Uint()) + (accessorOffset == nullptr ? 0u : accessorOffset->Uint());
    result.stride = viewStride == nullptr ? components * componentBytes : viewStride->Uint();
    result.count = count->Uint();
    result.componentType = componentType->Uint();
    result.components = components;
    return true;
}

template <typename T>
T ReadScalar(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    T result{};
    std::memcpy(&result, bytes.data() + offset, sizeof(T));
    return result;
}

float ReadFloat(const std::vector<std::uint8_t>& bytes, const Accessor& accessor, std::size_t index, std::size_t component)
{
    return ReadScalar<float>(bytes, accessor.offset + index * accessor.stride + component * sizeof(float));
}

std::uint32_t ReadUnsigned(const std::vector<std::uint8_t>& bytes, const Accessor& accessor, std::size_t index, std::size_t component)
{
    const std::size_t offset = accessor.offset + index * accessor.stride + component * ComponentSize(accessor.componentType);
    switch (accessor.componentType)
    {
    case 5121u: return ReadScalar<std::uint8_t>(bytes, offset);
    case 5123u: return ReadScalar<std::uint16_t>(bytes, offset);
    case 5125u: return ReadScalar<std::uint32_t>(bytes, offset);
    default: return 0u;
    }
}

struct Vec3 { float x = 0.0f; float y = 0.0f; float z = 0.0f; };
struct Quat { float x = 0.0f; float y = 0.0f; float z = 0.0f; float w = 1.0f; };
struct Matrix { std::array<float, 16u> m{}; };

Matrix Multiply(const Matrix& a, const Matrix& b)
{
    Matrix result{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                result.m[column * 4 + row] += a.m[k * 4 + row] * b.m[column * 4 + k];
    return result;
}

Vec3 TransformPoint(const Matrix& matrix, Vec3 point)
{
    return {matrix.m[0] * point.x + matrix.m[4] * point.y + matrix.m[8] * point.z + matrix.m[12],
            matrix.m[1] * point.x + matrix.m[5] * point.y + matrix.m[9] * point.z + matrix.m[13],
            matrix.m[2] * point.x + matrix.m[6] * point.y + matrix.m[10] * point.z + matrix.m[14]};
}

Vec3 TransformVector(const Matrix& matrix, Vec3 vector)
{
    return {matrix.m[0] * vector.x + matrix.m[4] * vector.y + matrix.m[8] * vector.z,
            matrix.m[1] * vector.x + matrix.m[5] * vector.y + matrix.m[9] * vector.z,
            matrix.m[2] * vector.x + matrix.m[6] * vector.y + matrix.m[10] * vector.z};
}

Matrix LocalMatrix(Vec3 translation, Quat rotation, Vec3 scale)
{
    const float x2 = rotation.x + rotation.x;
    const float y2 = rotation.y + rotation.y;
    const float z2 = rotation.z + rotation.z;
    const float xx = rotation.x * x2, xy = rotation.x * y2, xz = rotation.x * z2;
    const float yy = rotation.y * y2, yz = rotation.y * z2, zz = rotation.z * z2;
    const float wx = rotation.w * x2, wy = rotation.w * y2, wz = rotation.w * z2;
    Matrix result{};
    result.m = {{(1.0f - (yy + zz)) * scale.x, (xy + wz) * scale.x, (xz - wy) * scale.x, 0.0f,
                 (xy - wz) * scale.y, (1.0f - (xx + zz)) * scale.y, (yz + wx) * scale.y, 0.0f,
                 (xz + wy) * scale.z, (yz - wx) * scale.z, (1.0f - (xx + yy)) * scale.z, 0.0f,
                 translation.x, translation.y, translation.z, 1.0f}};
    return result;
}

Quat Normalise(Quat value)
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z + value.w * value.w);
    if (length > 0.00001f) { value.x /= length; value.y /= length; value.z /= length; value.w /= length; }
    return value;
}

Quat Nlerp(Quat a, Quat b, float t)
{
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f) { b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w; }
    return Normalise({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
}

Vec3 Normalise(Vec3 value)
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
    return length > 0.00001f ? Vec3{value.x / length, value.y / length, value.z / length} : Vec3{0.0f, 1.0f, 0.0f};
}

} // namespace

struct SkinnedMeshAsset::SourceVertex
{
    Vec3 position;
    Vec3 normal;
    Vec3 tangent{1.0f, 0.0f, 0.0f};
    float tangentSign = 1.0f;
    std::array<float, 2u> texcoord{};
    std::array<std::uint8_t, 4u> joints{};
    std::array<float, 4u> weights{};
};

struct SkinnedMeshAsset::Node
{
    std::string name;
    int parent = -1;
    Vec3 translation{};
    Quat rotation{};
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

struct SkinnedMeshAsset::Channel
{
    enum class Path { Translation, Rotation, Scale } path = Path::Translation;
    std::uint32_t node = 0u;
    std::vector<float> times;
    std::vector<std::array<float, 4u>> values;
};

struct SkinnedMeshAsset::Clip
{
    std::vector<Channel> channels;
    float duration = 0.0f;
    bool loops = false;
    bool constantPose = false;
};

struct SkinnedPlayerRigLayout
{
    std::vector<std::string> jointNames;
    std::vector<float> inverseBindMatrices;
};

struct SkinnedPlayerPoseData
{
    std::vector<Matrix> skinMatrices;
    std::vector<detail::SkinNormalTransport> normalTransports;
    std::shared_ptr<const SkinnedPlayerRigLayout> rig;
    SkinnedPlayerSockets sockets{};
};

SkinnedPlayerPose::SkinnedPlayerPose() : data_(std::make_unique<SkinnedPlayerPoseData>()) {}
SkinnedPlayerPose::~SkinnedPlayerPose() = default;
SkinnedPlayerPose::SkinnedPlayerPose(SkinnedPlayerPose&&) noexcept = default;
SkinnedPlayerPose& SkinnedPlayerPose::operator=(SkinnedPlayerPose&&) noexcept = default;
bool SkinnedPlayerPose::IsValid() const { return data_ && data_->rig; }
const SkinnedPlayerSockets& SkinnedPlayerPose::Sockets() const
{
    static const SkinnedPlayerSockets empty{};
    return IsValid() ? data_->sockets : empty;
}

const SkinnedClipSet& SkeletonCombatClipSet()
{
    static const SkinnedClipSet clips{{{
        {"Idle_5", true, true},
        {"Walking", true, true},
        {"Attack", false, true},
        {"Dead", false, true},
    }}};
    return clips;
}

const SkinnedClipSet& LichPlaceholderClipSet()
{
    // The source has no cast/attack animation. Leaving that slot optional is
    // intentional; the finale can hold Idle while its analytic staff attack
    // charges instead of pretending another clip is an authored cast.
    static const SkinnedClipSet clips{{{
        {"Idle_02", true, true},
        {"Walking", true, true},
        {"", false, false},
        {"Dead", false, true},
    }}};
    return clips;
}

float Dot(const Vec3& left, const Vec3& right)
{
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

Vec3 Cross(const Vec3& left, const Vec3& right)
{
    return {left.y * right.z - left.z * right.y,
            left.z * right.x - left.x * right.z,
            left.x * right.y - left.y * right.x};
}

Vec3 Subtract(const Vec3& left, const Vec3& right)
{
    return {left.x - right.x, left.y - right.y, left.z - right.z};
}

Vec3 Add(const Vec3& left, const Vec3& right)
{
    return {left.x + right.x, left.y + right.y, left.z + right.z};
}

Vec3 Scale(const Vec3& value, const float scale)
{
    return {value.x * scale, value.y * scale, value.z * scale};
}

float Length(const Vec3& value)
{
    return std::sqrt(std::max(Dot(value, value), 0.0f));
}

Quat FromToRotation(Vec3 from, Vec3 to)
{
    from = Normalise(from);
    to = Normalise(to);
    const float cosine = std::clamp(Dot(from, to), -1.0f, 1.0f);
    if (cosine > 0.99999f) return {};
    if (cosine < -0.99999f)
    {
        Vec3 axis = Cross(from, std::abs(from.x) < 0.8f ? Vec3{1.0f, 0.0f, 0.0f}
                                                           : Vec3{0.0f, 1.0f, 0.0f});
        axis = Normalise(axis);
        return {axis.x, axis.y, axis.z, 0.0f};
    }
    const Vec3 axis = Cross(from, to);
    return Normalise({axis.x, axis.y, axis.z, 1.0f + cosine});
}

Matrix RotationScaleAroundPoint(const Quat& rotation, const float scale,
                                const Vec3& pivot)
{
    Matrix translateToOrigin = LocalMatrix({-pivot.x, -pivot.y, -pivot.z}, {}, {1.0f, 1.0f, 1.0f});
    Matrix rotate = LocalMatrix({}, rotation, {scale, scale, scale});
    Matrix translateBack = LocalMatrix(pivot, {}, {1.0f, 1.0f, 1.0f});
    return Multiply(translateBack, Multiply(rotate, translateToOrigin));
}

Matrix RotationAroundPoint(const Quat& rotation, const Vec3& pivot)
{
    return RotationScaleAroundPoint(rotation, 1.0f, pivot);
}

Matrix ScaleAlongAxisAroundPoint(Vec3 axis, const float scale, const Vec3& pivot)
{
    axis = Normalise(axis);
    const float extra = scale - 1.0f;
    Matrix result{};
    result.m = {{1.0f + extra * axis.x * axis.x,
                 extra * axis.y * axis.x,
                 extra * axis.z * axis.x, 0.0f,
                 extra * axis.x * axis.y,
                 1.0f + extra * axis.y * axis.y,
                 extra * axis.z * axis.y, 0.0f,
                 extra * axis.x * axis.z,
                 extra * axis.y * axis.z,
                 1.0f + extra * axis.z * axis.z, 0.0f,
                 0.0f, 0.0f, 0.0f, 1.0f}};
    const Vec3 scaledPivot = TransformVector(result, pivot);
    result.m[12] = pivot.x - scaledPivot.x;
    result.m[13] = pivot.y - scaledPivot.y;
    result.m[14] = pivot.z - scaledPivot.z;
    return result;
}

Matrix RigidRotation(const Matrix& source)
{
    const Vec3 x = Normalise(Vec3{source.m[0], source.m[1], source.m[2]});
    const Vec3 rawY{source.m[4], source.m[5], source.m[6]};
    Vec3 y = Normalise(Subtract(rawY, Scale(x, Dot(rawY, x))));
    Vec3 z = Normalise(Cross(x, y));
    const Vec3 rawZ{source.m[8], source.m[9], source.m[10]};
    if (Dot(z, rawZ) < 0.0f)
    {
        y = Scale(y, -1.0f);
        z = Scale(z, -1.0f);
    }
    Matrix result{};
    result.m = {{x.x, x.y, x.z, 0.0f,
                 y.x, y.y, y.z, 0.0f,
                 z.x, z.y, z.z, 0.0f,
                 0.0f, 0.0f, 0.0f, 1.0f}};
    return result;
}

Quat RotationQuaternion(const Matrix& source)
{
    const Matrix rotation = RigidRotation(source);
    const float m00 = rotation.m[0], m01 = rotation.m[4], m02 = rotation.m[8];
    const float m10 = rotation.m[1], m11 = rotation.m[5], m12 = rotation.m[9];
    const float m20 = rotation.m[2], m21 = rotation.m[6], m22 = rotation.m[10];
    const float trace = m00 + m11 + m22;
    Quat result{};
    if (trace > 0.0f)
    {
        const float scale = std::sqrt(trace + 1.0f) * 2.0f;
        result.w = 0.25f * scale;
        result.x = (m21 - m12) / scale;
        result.y = (m02 - m20) / scale;
        result.z = (m10 - m01) / scale;
    }
    else if (m00 > m11 && m00 > m22)
    {
        const float scale = std::sqrt(std::max(0.0f, 1.0f + m00 - m11 - m22)) * 2.0f;
        result.w = (m21 - m12) / scale;
        result.x = 0.25f * scale;
        result.y = (m01 + m10) / scale;
        result.z = (m02 + m20) / scale;
    }
    else if (m11 > m22)
    {
        const float scale = std::sqrt(std::max(0.0f, 1.0f + m11 - m00 - m22)) * 2.0f;
        result.w = (m02 - m20) / scale;
        result.x = (m01 + m10) / scale;
        result.y = 0.25f * scale;
        result.z = (m12 + m21) / scale;
    }
    else
    {
        const float scale = std::sqrt(std::max(0.0f, 1.0f + m22 - m00 - m11)) * 2.0f;
        result.w = (m10 - m01) / scale;
        result.x = (m02 + m20) / scale;
        result.y = (m12 + m21) / scale;
        result.z = 0.25f * scale;
    }
    return Normalise(result);
}

Matrix RotationTranspose(const Matrix& rotation)
{
    Matrix result{};
    result.m = {{rotation.m[0], rotation.m[4], rotation.m[8], 0.0f,
                 rotation.m[1], rotation.m[5], rotation.m[9], 0.0f,
                 rotation.m[2], rotation.m[6], rotation.m[10], 0.0f,
                 0.0f, 0.0f, 0.0f, 1.0f}};
    return result;
}

const SkinnedClipSet& PlayerLocomotionClipSet()
{
    // Combat actions are authoritative procedural/IK layers. The reusable
    // biped carries only bounded locomotion clips and must never supply damage
    // timing through an imported attack animation.
    static const SkinnedClipSet clips{{{
        {"Idle", true, true},
        {"Walking", true, true},
        {"", false, false},
        {"", false, false},
    }}};
    return clips;
}

SkinnedMeshAsset::SkinnedMeshAsset() = default;
SkinnedMeshAsset::~SkinnedMeshAsset() = default;
SkinnedMeshAsset::SkinnedMeshAsset(SkinnedMeshAsset&&) noexcept = default;
SkinnedMeshAsset& SkinnedMeshAsset::operator=(SkinnedMeshAsset&&) noexcept = default;

bool SkinnedMeshAsset::LoadCombatClips(const std::string& glbPath, std::string& diagnostic)
{
    return LoadClips(glbPath, SkeletonCombatClipSet(), diagnostic);
}

bool SkinnedMeshAsset::LoadClips(const std::string& glbPath, const SkinnedClipSet& clipSet, std::string& diagnostic)
{
    return LoadClips(glbPath, std::span<const SkinnedClipBinding>(clipSet.clips), diagnostic);
}

bool SkinnedMeshAsset::LoadClips(const std::string& glbPath,
                               std::span<const SkinnedClipBinding> bindings, std::string& diagnostic)
{
    loaded_ = false;
    playerRigLayout_.reset();
    compatiblePoseRig_.reset();
    hasTexcoords_ = false;
    hasTangents_ = false;
    vertices_.clear(); expandedIndices_.clear(); primitiveRanges_.clear(); nodes_.clear(); joints_.clear(); inverseBindMatrices_.clear(); clips_.clear(); idleBootMinimumY_.clear(); walkingBootMinimumY_.clear(); bootGroundingVertexIndices_.clear(); skinnedUniqueVertices_.clear(); texturedSkinScratch_.clear();
    if (bindings.empty() || bindings.size() > kMaximumClipBindings)
    {
        diagnostic = "Skinned clip bindings must contain between one and seven semantic slots.";
        return false;
    }
    std::ifstream stream(glbPath, std::ios::binary);
    if (!stream)
    {
        diagnostic = "Could not open skeleton GLB: " + glbPath;
        return false;
    }
    stream.seekg(0, std::ios::end);
    const std::size_t fileSize = static_cast<std::size_t>(stream.tellg());
    stream.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> file(fileSize);
    if (fileSize < 20u || !stream.read(reinterpret_cast<char*>(file.data()), static_cast<std::streamsize>(file.size())))
    {
        diagnostic = "Could not read skeleton GLB.";
        return false;
    }
    if (ReadScalar<std::uint32_t>(file, 0u) != 0x46546c67u || ReadScalar<std::uint32_t>(file, 4u) != 2u)
    {
        diagnostic = "Skeleton asset is not a glTF 2.0 GLB.";
        return false;
    }
    std::size_t cursor = 12u;
    std::string json;
    std::vector<std::uint8_t> binary;
    while (cursor + 8u <= file.size())
    {
        const std::uint32_t length = ReadScalar<std::uint32_t>(file, cursor);
        const std::uint32_t type = ReadScalar<std::uint32_t>(file, cursor + 4u);
        cursor += 8u;
        if (cursor + length > file.size()) { diagnostic = "Skeleton GLB chunk is truncated."; return false; }
        if (type == 0x4e4f534au) json.assign(reinterpret_cast<const char*>(file.data() + cursor), length);
        if (type == 0x004e4942u) binary.assign(file.begin() + static_cast<std::ptrdiff_t>(cursor), file.begin() + static_cast<std::ptrdiff_t>(cursor + length));
        cursor += length;
    }
    JsonValue root;
    JsonParser parser(json);
    if (json.empty() || binary.empty() || !parser.Parse(root, diagnostic)) return false;
    const std::vector<JsonValue>* accessors = nullptr;
    const std::vector<JsonValue>* views = nullptr;
    const std::vector<JsonValue>* meshes = nullptr;
    const std::vector<JsonValue>* skins = nullptr;
    const std::vector<JsonValue>* nodes = nullptr;
    const std::vector<JsonValue>* animations = nullptr;
    if (!GetArrayMember(root, "accessors", accessors, diagnostic) || !GetArrayMember(root, "bufferViews", views, diagnostic) ||
        !GetArrayMember(root, "meshes", meshes, diagnostic) || !GetArrayMember(root, "skins", skins, diagnostic) ||
        !GetArrayMember(root, "nodes", nodes, diagnostic) || !GetArrayMember(root, "animations", animations, diagnostic) ||
        meshes->empty() || skins->empty()) return false;

    const JsonValue* primitives = (*meshes)[0].Find("primitives");
    if (primitives == nullptr || primitives->type != JsonType::Array || primitives->array.empty())
    {
        diagnostic = "Skeleton GLB does not contain its expected mesh primitives.";
        return false;
    }
    const JsonValue* materialValues = root.Find("materials");
    bool allPrimitivesHaveTexcoords = true;
    bool allPrimitivesHaveTangents = true;
    for (const JsonValue& primitive : primitives->array)
    {
        const JsonValue* attributes = primitive.Find("attributes");
        const JsonValue* indexAccessor = primitive.Find("indices");
        if (attributes == nullptr || indexAccessor == nullptr)
        {
            diagnostic = "Skeleton GLB contains an incomplete mesh primitive.";
            return false;
        }
        const JsonValue* position = attributes->Find("POSITION");
        const JsonValue* normal = attributes->Find("NORMAL");
        const JsonValue* tangent = attributes->Find("TANGENT");
        const JsonValue* texcoord = attributes->Find("TEXCOORD_0");
        const JsonValue* joint = attributes->Find("JOINTS_0");
        const JsonValue* weight = attributes->Find("WEIGHTS_0");
        Accessor positions, normals, tangents, texcoords, joints, weights, indices;
        if (position == nullptr || normal == nullptr || joint == nullptr || weight == nullptr ||
            !ReadAccessor(*accessors, *views, position->Uint(), positions, diagnostic) ||
            !ReadAccessor(*accessors, *views, normal->Uint(), normals, diagnostic) ||
            !ReadAccessor(*accessors, *views, joint->Uint(), joints, diagnostic) ||
            !ReadAccessor(*accessors, *views, weight->Uint(), weights, diagnostic) ||
            !ReadAccessor(*accessors, *views, indexAccessor->Uint(), indices, diagnostic) ||
            positions.count != normals.count || positions.count != joints.count ||
            positions.count != weights.count || positions.componentType != 5126u ||
            normals.componentType != 5126u || weights.componentType != 5126u ||
            joints.componentType != 5121u || indices.componentType != 5123u ||
            indices.count % 3u != 0u)
        {
            diagnostic = "Skeleton GLB mesh primitive layout is not the audited derivative layout.";
            return false;
        }
        const bool primitiveHasTexcoords = texcoord != nullptr;
        const bool primitiveHasTangents = tangent != nullptr;
        allPrimitivesHaveTexcoords = allPrimitivesHaveTexcoords && primitiveHasTexcoords;
        allPrimitivesHaveTangents = allPrimitivesHaveTangents && primitiveHasTangents;
        if (primitiveHasTexcoords &&
            (!ReadAccessor(*accessors, *views, texcoord->Uint(), texcoords, diagnostic) ||
             texcoords.count != positions.count || texcoords.componentType != 5126u ||
             texcoords.components != 2u))
        {
            diagnostic = "Skinned GLB TEXCOORD_0 layout is unsupported.";
            return false;
        }
        if (primitiveHasTangents &&
            (!ReadAccessor(*accessors, *views, tangent->Uint(), tangents, diagnostic) ||
             tangents.count != positions.count || tangents.componentType != 5126u ||
             tangents.components != 4u))
        {
            diagnostic = "Skinned GLB TANGENT layout is unsupported.";
            return false;
        }

        const std::size_t vertexBase = vertices_.size();
        vertices_.resize(vertexBase + positions.count);
        for (std::size_t i = 0u; i < positions.count; ++i)
        {
            SourceVertex& vertex = vertices_[vertexBase + i];
            vertex.position = {ReadFloat(binary, positions, i, 0u),
                               ReadFloat(binary, positions, i, 1u),
                               ReadFloat(binary, positions, i, 2u)};
            vertex.normal = {ReadFloat(binary, normals, i, 0u),
                             ReadFloat(binary, normals, i, 1u),
                             ReadFloat(binary, normals, i, 2u)};
            if (primitiveHasTangents)
            {
                vertex.tangent = {ReadFloat(binary, tangents, i, 0u),
                                  ReadFloat(binary, tangents, i, 1u),
                                  ReadFloat(binary, tangents, i, 2u)};
                const float sign = ReadFloat(binary, tangents, i, 3u);
                if (!std::isfinite(sign))
                {
                    diagnostic = "Skinned GLB tangent handedness is not finite.";
                    return false;
                }
                vertex.tangentSign = sign < 0.0f ? -1.0f : 1.0f;
            }
            if (primitiveHasTexcoords)
            {
                vertex.texcoord = {ReadFloat(binary, texcoords, i, 0u),
                                   ReadFloat(binary, texcoords, i, 1u)};
            }
            for (std::size_t component = 0u; component < 4u; ++component)
            {
                vertex.joints[component] = static_cast<std::uint8_t>(
                    ReadUnsigned(binary, joints, i, component));
                vertex.weights[component] = ReadFloat(binary, weights, i, component);
            }
            for (const float value : {vertex.position.x, vertex.position.y, vertex.position.z,
                    vertex.normal.x, vertex.normal.y, vertex.normal.z,
                    vertex.tangent.x, vertex.tangent.y, vertex.tangent.z,
                    vertex.texcoord[0], vertex.texcoord[1],
                    vertex.weights[0], vertex.weights[1], vertex.weights[2], vertex.weights[3]})
            {
                if (!std::isfinite(value))
                {
                    diagnostic = "Skinned GLB vertex attribute is not finite.";
                    return false;
                }
            }
        }

        SkinnedPrimitiveRange range;
        range.firstExpandedVertex = expandedIndices_.size();
        range.expandedVertexCount = indices.count;
        range.firstUniqueVertex = vertexBase;
        range.uniqueVertexCount = positions.count;
        if (const JsonValue* materialIndex = primitive.Find("material");
            materialIndex != nullptr && materialValues != nullptr &&
            materialValues->type == JsonType::Array &&
            materialIndex->Uint() < materialValues->array.size())
        {
            if (const JsonValue* name = materialValues->array[materialIndex->Uint()].Find("name");
                name != nullptr && name->type == JsonType::String)
            {
                range.materialName = name->string;
            }
        }
        for (std::size_t i = 0u; i < indices.count; ++i)
        {
            const std::uint32_t localIndex = ReadUnsigned(binary, indices, i, 0u);
            if (localIndex >= positions.count)
            {
                diagnostic = "Skeleton GLB primitive index is out of range.";
                return false;
            }
            expandedIndices_.push_back(static_cast<std::uint32_t>(vertexBase) + localIndex);
        }
        primitiveRanges_.push_back(std::move(range));
    }
    hasTexcoords_ = allPrimitivesHaveTexcoords;
    hasTangents_ = allPrimitivesHaveTangents;
    for (std::size_t vertex = 0u; vertex < vertices_.size(); ++vertex)
    {
        // The authored player is 1.8 m and ground-centred. Only bind vertices
        // below 0.45 m can become the boot sole under the bounded walk clip;
        // evaluating this subset makes exact per-pose grounding cheap without
        // another full CPU skin/refit pass.
        if (vertices_[vertex].position.y <= 0.45f)
            bootGroundingVertexIndices_.push_back(
                static_cast<std::uint32_t>(vertex));
    }

    nodes_.resize(nodes->size());
    for (std::size_t nodeIndex = 0u; nodeIndex < nodes_.size(); ++nodeIndex)
    {
        const JsonValue& node = (*nodes)[nodeIndex];
        if (const JsonValue* name = node.Find("name"); name != nullptr && name->type == JsonType::String)
        {
            nodes_[nodeIndex].name = name->string;
        }
        const auto readVec = [&node](std::string_view name, float* destination, std::size_t count) {
            const JsonValue* value = node.Find(name);
            if (value != nullptr && value->type == JsonType::Array && value->array.size() == count)
                for (std::size_t i = 0u; i < count; ++i) destination[i] = value->array[i].Float();
        };
        readVec("translation", &nodes_[nodeIndex].translation.x, 3u);
        readVec("rotation", &nodes_[nodeIndex].rotation.x, 4u);
        readVec("scale", &nodes_[nodeIndex].scale.x, 3u);
        if (const JsonValue* extras = node.Find("extras");
            extras != nullptr && extras->type == JsonType::Object)
        {
            const JsonValue* schema = extras->Find("hordeBootGroundingSchema");
            if (schema != nullptr)
            {
                const JsonValue* idle = extras->Find("hordeIdleBootMinimumY");
                const JsonValue* walking = extras->Find("hordeWalkingBootMinimumY");
                if (schema->type != JsonType::Number || schema->Uint() != 1u ||
                    idle == nullptr || walking == nullptr ||
                    idle->type != JsonType::Array ||
                    walking->type != JsonType::Array ||
                    idle->array.size() < 16u || idle->array.size() > 256u ||
                    idle->array.size() != walking->array.size() ||
                    !idleBootMinimumY_.empty() || !walkingBootMinimumY_.empty())
                {
                    diagnostic = "Skinned GLB has an invalid or duplicate boot-grounding profile.";
                    return false;
                }
                const auto readProfile = [&diagnostic](
                    const JsonValue& source, std::vector<float>& destination) {
                    destination.reserve(source.array.size());
                    for (const JsonValue& sample : source.array)
                    {
                        const float minimumY = sample.Float();
                        if (sample.type != JsonType::Number ||
                            !std::isfinite(minimumY) ||
                            std::abs(minimumY) > 0.075f)
                        {
                            diagnostic = "Skinned GLB boot-grounding sample exceeded the audited +/-75 mm envelope.";
                            return false;
                        }
                        destination.push_back(minimumY);
                    }
                    return true;
                };
                if (!readProfile(*idle, idleBootMinimumY_) ||
                    !readProfile(*walking, walkingBootMinimumY_))
                    return false;
            }
        }
        if (const JsonValue* children = node.Find("children"); children != nullptr)
        {
            for (const JsonValue& child : children->array)
            {
                if (child.type != JsonType::Number || child.number < 0.0 ||
                    child.number >= static_cast<double>(nodes_.size()) ||
                    std::floor(child.number) != child.number ||
                    nodes_[child.Uint()].parent >= 0)
                {
                    diagnostic = "Skinned GLB hierarchy has an invalid child or multiple parents.";
                    return false;
                }
                nodes_[child.Uint()].parent = static_cast<int>(nodeIndex);
            }
        }
    }
    for (std::size_t node = 0u; node < nodes_.size(); ++node)
    {
        int ancestor = static_cast<int>(node);
        std::size_t depth = 0u;
        while (ancestor >= 0)
        {
            if (++depth > nodes_.size())
            {
                diagnostic = "Skinned GLB hierarchy contains a cycle.";
                return false;
            }
            ancestor = nodes_[static_cast<std::size_t>(ancestor)].parent;
        }
    }
    const JsonValue& skin = (*skins)[0];
    const JsonValue* skinJoints = skin.Find("joints");
    const JsonValue* inverseBind = skin.Find("inverseBindMatrices");
    if (skinJoints == nullptr || inverseBind == nullptr || skinJoints->array.empty()) { diagnostic = "Skeleton GLB skin is incomplete."; return false; }
    for (const JsonValue& value : skinJoints->array) joints_.push_back(value.Uint());
    Accessor inverseBinds;
    if (!ReadAccessor(*accessors, *views, inverseBind->Uint(), inverseBinds, diagnostic) || inverseBinds.componentType != 5126u || inverseBinds.components != 16u || inverseBinds.count != joints_.size())
    {
        diagnostic = "Skeleton GLB inverse bind matrices are unsupported.";
        return false;
    }
    inverseBindMatrices_.resize(inverseBinds.count * 16u);
    for (std::size_t i = 0u; i < inverseBindMatrices_.size(); ++i)
    {
        inverseBindMatrices_[i] = ReadFloat(binary, inverseBinds, i / 16u, i % 16u);
        if (!std::isfinite(inverseBindMatrices_[i]))
        {
            diagnostic = "Skinned GLB inverse-bind matrix is not finite.";
            return false;
        }
    }

    for (std::size_t clipIndex = 0u; clipIndex < bindings.size(); ++clipIndex)
    {
        const SkinnedClipBinding& binding = bindings[clipIndex];
        const JsonValue* sourceAnimation = nullptr;
        if (!binding.name.empty()) for (const JsonValue& animation : *animations)
        {
            const JsonValue* name = animation.Find("name");
            if (name != nullptr && name->string == binding.name)
            {
                sourceAnimation = &animation;
                break;
            }
        }
        if (sourceAnimation == nullptr)
        {
            if (binding.required)
            {
                diagnostic = "Skinned GLB is missing required clip: " + binding.name;
                return false;
            }
            clips_.emplace_back();
            continue;
        }
        const JsonValue* samplers = sourceAnimation->Find("samplers");
        const JsonValue* animationChannels = sourceAnimation->Find("channels");
        if (samplers == nullptr || animationChannels == nullptr)
        {
            diagnostic = "Skinned clip is incomplete: " + binding.name;
            return false;
        }

        Clip clip;
        clip.loops = binding.loops;
        for (const JsonValue& sourceChannel : animationChannels->array)
        {
            const JsonValue* samplerIndex = sourceChannel.Find("sampler");
            const JsonValue* target = sourceChannel.Find("target");
            const JsonValue* targetNode = target == nullptr ? nullptr : target->Find("node");
            const JsonValue* path = target == nullptr ? nullptr : target->Find("path");
            if (samplerIndex == nullptr || targetNode == nullptr || path == nullptr || samplerIndex->Uint() >= samplers->array.size()) continue;
            if (targetNode->type != JsonType::Number || targetNode->number < 0.0 ||
                targetNode->number >= static_cast<double>(nodes_.size()) ||
                std::floor(targetNode->number) != targetNode->number)
            {
                diagnostic = "Skinned animation channel has an invalid target node.";
                return false;
            }
            const JsonValue& sampler = samplers->array[samplerIndex->Uint()];
            const JsonValue* input = sampler.Find("input");
            const JsonValue* output = sampler.Find("output");
            if (input == nullptr || output == nullptr) continue;
            Accessor inputAccessor, outputAccessor;
            if (!ReadAccessor(*accessors, *views, input->Uint(), inputAccessor, diagnostic) || !ReadAccessor(*accessors, *views, output->Uint(), outputAccessor, diagnostic) ||
                inputAccessor.componentType != 5126u || outputAccessor.componentType != 5126u || inputAccessor.count != outputAccessor.count ||
                (path->string != "translation" && path->string != "rotation" && path->string != "scale")) return false;
            if (inputAccessor.components != 1u || inputAccessor.count == 0u ||
                outputAccessor.components != (path->string == "rotation" ? 4u : 3u))
            {
                diagnostic = "Skinned animation channel accessor shape is invalid.";
                return false;
            }
            Channel channel;
            channel.node = targetNode->Uint();
            channel.path = path->string == "rotation" ? Channel::Path::Rotation : (path->string == "scale" ? Channel::Path::Scale : Channel::Path::Translation);
            channel.times.resize(inputAccessor.count);
            channel.values.resize(outputAccessor.count);
            for (std::size_t key = 0u; key < channel.times.size(); ++key)
            {
                channel.times[key] = ReadFloat(binary, inputAccessor, key, 0u);
                if (!std::isfinite(channel.times[key]) || channel.times[key] < 0.0f ||
                    (key > 0u && channel.times[key] <= channel.times[key - 1u]))
                {
                    diagnostic = "Skinned animation key times must be finite and increasing.";
                    return false;
                }
                clip.duration = std::max(clip.duration, channel.times[key]);
                for (std::size_t component = 0u; component < outputAccessor.components; ++component) channel.values[key][component] = ReadFloat(binary, outputAccessor, key, component);
                if (outputAccessor.components == 3u) channel.values[key][3u] = 0.0f;
                for (const float value : channel.values[key])
                {
                    if (!std::isfinite(value))
                    {
                        diagnostic = "Skinned animation channel value is not finite.";
                        return false;
                    }
                }
            }
            clip.channels.push_back(std::move(channel));
        }
        if (clip.duration <= 0.0f || clip.channels.empty())
        {
            diagnostic = "Skinned clip contains no usable animation channels: " + binding.name;
            return false;
        }
        clip.constantPose = std::all_of(clip.channels.begin(), clip.channels.end(), [](const Channel& channel) {
            return std::all_of(channel.values.begin() + 1, channel.values.end(),
                [&](const auto& key) {
                    return std::memcmp(key.data(), channel.values.front().data(), key.size() * sizeof(float)) == 0;
                });
        });
        clips_.push_back(std::move(clip));
    }
    auto rig = std::make_shared<SkinnedPlayerRigLayout>();
    rig->inverseBindMatrices = inverseBindMatrices_;
    for (const auto joint : joints_)
    {
        if (joint >= nodes_.size())
        {
            diagnostic = "Skinned rig joint node is invalid.";
            return false;
        }
        rig->jointNames.push_back(nodes_[joint].name);
    }
    playerRigLayout_ = std::move(rig);
    loaded_ = true;
    diagnostic.clear();
    return true;
}

float SkinnedMeshAsset::ClipDuration(SkinnedClip clip) const
{
    const std::size_t index = static_cast<std::size_t>(clip);
    return index < clips_.size() ? clips_[index].duration : 0.0f;
}

bool SkinnedMeshAsset::HasConstantClipPose(SkinnedClip clip) const
{
    const auto index = static_cast<std::size_t>(clip);
    return loaded_ && index < clips_.size() && clips_[index].constantPose;
}

bool SkinnedMeshAsset::BootGroundingMinimumY(
    const SkinnedClip clip,
    const float timeSeconds,
    float& minimumY,
    std::string& diagnostic) const
{
    const std::vector<float>* authoredProfile = nullptr;
    if (clip == SkinnedClip::Idle) authoredProfile = &idleBootMinimumY_;
    if (clip == SkinnedClip::Walking) authoredProfile = &walkingBootMinimumY_;
    const std::size_t clipIndex = static_cast<std::size_t>(clip);
    if (!loaded_ || authoredProfile == nullptr || authoredProfile->empty() ||
        clipIndex >= clips_.size() || bootGroundingVertexIndices_.empty())
    {
        diagnostic = "Skinned player asset has no compatible boot-grounding profile.";
        return false;
    }
    const Clip& sourceClip = clips_[clipIndex];
    if (sourceClip.channels.empty() || sourceClip.duration <= 0.0f)
    {
        diagnostic = "Skinned player boot grounding requested an unmapped clip.";
        return false;
    }
    std::vector<Node> pose = nodes_;
    const float time = sourceClip.loops
        ? std::fmod(std::max(timeSeconds, 0.0f), sourceClip.duration)
        : std::clamp(timeSeconds, 0.0f, sourceClip.duration);
    for (const Channel& channel : sourceClip.channels)
    {
        if (channel.node >= pose.size() || channel.times.empty()) continue;
        const auto upper = std::upper_bound(
            channel.times.begin(), channel.times.end(), time);
        const std::size_t next = upper == channel.times.end()
            ? (sourceClip.loops ? 0u : channel.times.size() - 1u)
            : static_cast<std::size_t>(upper - channel.times.begin());
        const std::size_t previous = next == 0u
            ? channel.times.size() - 1u : next - 1u;
        const float previousTime = channel.times[previous];
        const float nextTime = next == 0u
            ? sourceClip.duration : channel.times[next];
        const float sampledTime = next == 0u && time < previousTime
            ? time + sourceClip.duration : time;
        const float fraction = nextTime > previousTime
            ? std::clamp((sampledTime - previousTime) /
                         (nextTime - previousTime), 0.0f, 1.0f)
            : 0.0f;
        const auto& a = channel.values[previous];
        const auto& b = channel.values[next];
        if (channel.path == Channel::Path::Rotation)
            pose[channel.node].rotation = Nlerp(
                {a[0], a[1], a[2], a[3]},
                {b[0], b[1], b[2], b[3]}, fraction);
        else
        {
            const Vec3 value{
                a[0] + (b[0] - a[0]) * fraction,
                a[1] + (b[1] - a[1]) * fraction,
                a[2] + (b[2] - a[2]) * fraction};
            if (channel.path == Channel::Path::Translation)
                pose[channel.node].translation = value;
            else
                pose[channel.node].scale = value;
        }
    }
    std::vector<Matrix> globals(pose.size());
    std::vector<bool> computed(pose.size(), false);
    const auto resolveGlobal = [&pose, &globals, &computed](
        auto&& self, const std::size_t node) -> Matrix {
        if (computed[node]) return globals[node];
        const Matrix local = LocalMatrix(
            pose[node].translation, pose[node].rotation, pose[node].scale);
        globals[node] = pose[node].parent < 0
            ? local
            : Multiply(self(self, static_cast<std::size_t>(pose[node].parent)),
                       local);
        computed[node] = true;
        return globals[node];
    };
    std::vector<Matrix> skinMatrices(joints_.size());
    for (std::size_t joint = 0u; joint < joints_.size(); ++joint)
    {
        if (joints_[joint] >= pose.size())
        {
            diagnostic = "Player boot grounding joint node is invalid.";
            return false;
        }
        Matrix inverse{};
        std::memcpy(inverse.m.data(),
                    inverseBindMatrices_.data() + joint * 16u,
                    sizeof(float) * 16u);
        skinMatrices[joint] = Multiply(
            resolveGlobal(resolveGlobal, joints_[joint]), inverse);
    }
    minimumY = std::numeric_limits<float>::infinity();
    for (const std::uint32_t vertexIndex : bootGroundingVertexIndices_)
    {
        const SourceVertex& source = vertices_[vertexIndex];
        float skinnedY = 0.0f;
        for (std::size_t influence = 0u; influence < 4u; ++influence)
        {
            const float weight = source.weights[influence];
            const std::size_t joint = source.joints[influence];
            if (weight <= 0.00001f || joint >= skinMatrices.size()) continue;
            skinnedY += TransformPoint(
                skinMatrices[joint], source.position).y * weight;
        }
        minimumY = std::min(minimumY, skinnedY);
    }
    if (!std::isfinite(minimumY) || minimumY < -0.075f || minimumY > 0.075f)
    {
        diagnostic = "Exact player boot grounding exceeded the audited +/-75 mm envelope.";
        return false;
    }
    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::ValidateStaticVertexLayout(const assets::StaticMeshAsset& asset,
                                                 std::string& diagnostic) const
{
    const auto reject = [&diagnostic]() {
        diagnostic = "Skinned/static vertex layout disagrees on primitive identity, indices or UV ordering.";
        return false;
    };
    if (!loaded_ || !hasTexcoords_ || asset.vertices.size() != vertices_.size() ||
        asset.indices.size() != expandedIndices_.size() ||
        asset.primitives.size() != primitiveRanges_.size()) return reject();
    for (std::size_t i = 0; i < primitiveRanges_.size(); ++i)
    {
        const auto& skin = primitiveRanges_[i];
        const auto& fixed = asset.primitives[i];
        if (fixed.materialIndex >= asset.materials.size() ||
            asset.materials[fixed.materialIndex].name != skin.materialName ||
            fixed.vertexOffset != skin.firstUniqueVertex ||
            fixed.indexOffset != skin.firstExpandedVertex ||
            fixed.indexCount != skin.expandedVertexCount ||
            skin.firstUniqueVertex > vertices_.size() ||
            skin.uniqueVertexCount > vertices_.size() - skin.firstUniqueVertex ||
            skin.firstExpandedVertex > expandedIndices_.size() ||
            skin.expandedVertexCount > expandedIndices_.size() - skin.firstExpandedVertex)
            return reject();
        for (std::size_t j = 0; j < skin.expandedVertexCount; ++j)
        {
            const auto local = asset.indices[skin.firstExpandedVertex + j];
            if (local >= skin.uniqueVertexCount ||
                skin.firstUniqueVertex + local != expandedIndices_[skin.firstExpandedVertex + j])
                return reject();
        }
    }
    for (std::size_t i = 0; i < vertices_.size(); ++i)
        if (asset.vertices[i].uv0[0] != vertices_[i].texcoord[0] ||
            asset.vertices[i].uv0[1] != vertices_[i].texcoord[1]) return reject();
    diagnostic.clear();
    return true;
}

std::size_t SkinnedMeshAsset::UniqueVertexCount() const
{
    return vertices_.size();
}

bool SkinnedMeshAsset::HasNode(const std::string_view name) const
{
    return std::any_of(nodes_.begin(), nodes_.end(), [name](const Node& node) {
        return node.name == name;
    });
}

bool SkinnedMeshAsset::ApplyAdditiveNodeRotations(
    std::vector<Node>& pose,const std::span<const SkinnedNodeRotation> additiveNodeRotations,
    std::string& diagnostic) const
{
    for(std::size_t rotationIndex=0;rotationIndex<additiveNodeRotations.size();++rotationIndex) {
        const SkinnedNodeRotation& additive=additiveNodeRotations[rotationIndex];
        const auto node=std::find_if(nodes_.begin(),nodes_.end(),[&additive](const Node& candidate) {
            return candidate.name==additive.nodeName;
        });
        if(node==nodes_.end()) {
            diagnostic="Skinned asset is missing additive rotation node: "+std::string(additive.nodeName);
            return false;
        }
        for(std::size_t previous=0;previous<rotationIndex;++previous) {
            if(additiveNodeRotations[previous].nodeName==additive.nodeName) {
                diagnostic="Skinned additive node rotations contain a duplicate node name.";
                return false;
            }
        }
        const auto& value=additive.rotation;
        const float lengthSquared=value[0]*value[0]+value[1]*value[1]+
            value[2]*value[2]+value[3]*value[3];
        if(!std::isfinite(lengthSquared)||lengthSquared<=1.0e-12f) {
            diagnostic="Skinned additive node rotation is not a finite nonzero quaternion.";
            return false;
        }
        if(value[0]==0.f&&value[1]==0.f&&value[2]==0.f&&value[3]==1.f)continue;
        const auto index=static_cast<std::size_t>(node-nodes_.begin());
        const Quat delta=Normalise({value[0],value[1],value[2],value[3]});
        const Quat base=pose[index].rotation;
        pose[index].rotation=Normalise({
            base.w*delta.x+base.x*delta.w+base.y*delta.z-base.z*delta.y,
            base.w*delta.y-base.x*delta.z+base.y*delta.w+base.z*delta.x,
            base.w*delta.z+base.x*delta.y-base.y*delta.x+base.z*delta.w,
            base.w*delta.w-base.x*delta.x-base.y*delta.y-base.z*delta.z});
    }
    return true;
}

bool SkinnedMeshAsset::NodeTransforms(
    const SkinnedClip clipId,
    const float timeSeconds,
    const std::span<const std::string_view> nodeNames,
    const std::span<SkinnedNodeTransform> outputs,
    std::string& diagnostic,
    const std::span<const SkinnedNodeRotation> additiveNodeRotations) const
{
    if (!loaded_)
    {
        diagnostic = "Skinned model was not loaded.";
        return false;
    }
    const std::size_t clipIndex = static_cast<std::size_t>(clipId);
    if (clipIndex >= clips_.size() || clips_[clipIndex].channels.empty() ||
        clips_[clipIndex].duration <= 0.0f)
    {
        diagnostic = "Requested skinned clip is not mapped.";
        return false;
    }
    if (nodeNames.size() != outputs.size())
    {
        diagnostic = "Node transform batch size does not match requested names.";
        return false;
    }
    if (nodeNames.size() > kMaximumNodeTransformBatchSize)
    {
        diagnostic = "Node transform batch exceeds the 32-node limit.";
        return false;
    }
    if (!std::isfinite(timeSeconds))
    {
        diagnostic = "Requested skinned transform time is not finite.";
        return false;
    }
    if (nodeNames.empty())
    {
        diagnostic.clear();
        return true;
    }

    std::array<std::size_t, kMaximumNodeTransformBatchSize> requestedNodes{};
    for (std::size_t requestIndex = 0u; requestIndex < nodeNames.size(); ++requestIndex)
    {
        const std::string_view nodeName = nodeNames[requestIndex];
        const auto nodeIt = std::find_if(nodes_.begin(), nodes_.end(),
            [nodeName](const Node& node) { return node.name == nodeName; });
        if (nodeIt == nodes_.end())
        {
            diagnostic = "Skinned asset is missing node: " + std::string(nodeName);
            return false;
        }
        requestedNodes[requestIndex] = static_cast<std::size_t>(nodeIt - nodes_.begin());
    }

    const Clip& clip = clips_[clipIndex];
    std::vector<Node> pose = nodes_;
    const float time = clip.loops
        ? std::fmod(std::max(timeSeconds, 0.0f), clip.duration)
        : std::clamp(timeSeconds, 0.0f, clip.duration);
    for (const Channel& channel : clip.channels)
    {
        if (channel.node >= pose.size() || channel.times.empty()) continue;
        const auto upper = std::upper_bound(channel.times.begin(), channel.times.end(), time);
        const std::size_t next = upper == channel.times.end()
            ? (clip.loops ? 0u : channel.times.size() - 1u)
            : static_cast<std::size_t>(upper - channel.times.begin());
        const std::size_t previous = next == 0u ? channel.times.size() - 1u : next - 1u;
        const float previousTime = channel.times[previous];
        const float nextTime = next == 0u ? clip.duration : channel.times[next];
        const float sampledTime = next == 0u && time < previousTime ? time + clip.duration : time;
        const float fraction = nextTime > previousTime
            ? std::clamp((sampledTime - previousTime) / (nextTime - previousTime), 0.0f, 1.0f)
            : 0.0f;
        const auto& a = channel.values[previous];
        const auto& b = channel.values[next];
        if (channel.path == Channel::Path::Rotation)
        {
            pose[channel.node].rotation = Nlerp(
                {a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, fraction);
        }
        else
        {
            const Vec3 value{a[0] + (b[0] - a[0]) * fraction,
                             a[1] + (b[1] - a[1]) * fraction,
                             a[2] + (b[2] - a[2]) * fraction};
            if (channel.path == Channel::Path::Translation) pose[channel.node].translation = value;
            else pose[channel.node].scale = value;
        }
    }

    if(!ApplyAdditiveNodeRotations(pose,additiveNodeRotations,diagnostic))return false;

    std::vector<Matrix> globals(pose.size());
    std::vector<bool> computed(pose.size(), false);
    const auto resolveGlobal = [&pose, &globals, &computed](auto&& self, const std::size_t node) -> Matrix {
        if (computed[node]) return globals[node];
        const Matrix local = LocalMatrix(pose[node].translation, pose[node].rotation, pose[node].scale);
        globals[node] = pose[node].parent < 0
            ? local
            : Multiply(self(self, static_cast<std::size_t>(pose[node].parent)), local);
        computed[node] = true;
        return globals[node];
    };

    std::array<SkinnedNodeTransform, kMaximumNodeTransformBatchSize> evaluated{};
    for (std::size_t requestIndex = 0u; requestIndex < nodeNames.size(); ++requestIndex)
    {
        evaluated[requestIndex] = resolveGlobal(resolveGlobal, requestedNodes[requestIndex]).m;
    }
    for (std::size_t requestIndex = 0u; requestIndex < nodeNames.size(); ++requestIndex)
    {
        outputs[requestIndex] = evaluated[requestIndex];
    }
    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::NodeTransform(const SkinnedClip clipId,
                                     const float timeSeconds,
                                     const std::string_view nodeName,
                                     SkinnedNodeTransform& output,
                                     std::string& diagnostic) const
{
    const std::array<std::string_view, 1u> names{{nodeName}};
    std::array<SkinnedNodeTransform, 1u> transforms{};
    if (!NodeTransforms(clipId, timeSeconds, names, transforms, diagnostic))
    {
        return false;
    }
    output = transforms[0];
    return true;
}
bool SkinnedMeshAsset::Skin(
    SkinnedClip clipId, float timeSeconds, std::vector<SkinnedRtVertex>& output,
    std::string& diagnostic,
    const std::span<const SkinnedNodeRotation> additiveNodeRotations, SkinWorkMetrics* work,
    const SkinnedClipBlend* blend) const
{
    if(work)*work={};
    if (!SkinUniqueGeometry(clipId, timeSeconds, diagnostic, additiveNodeRotations, nullptr, blend, work)) return false;
    SkinWorkScope copyScope(work?&work->copyNanoseconds:nullptr);
    output.resize(expandedIndices_.size());
    for (std::size_t index = 0u; index < expandedIndices_.size(); ++index)
        output[index] = skinnedUniqueVertices_[expandedIndices_[index]];
    if(work){work->copyBytes+=output.size()*sizeof(output.front());++work->copies;}
    return true;
}

bool SkinnedMeshAsset::SkinUniqueGeometry(
    SkinnedClip clipId, float timeSeconds, std::string& diagnostic,
    const std::span<const SkinnedNodeRotation> additiveNodeRotations,
    std::vector<SkinnedPbrTangent>* outputTangents, const SkinnedClipBlend* blend, SkinWorkMetrics* work) const
{
    SkinWorkScope animationScope(work?&work->animationNanoseconds:nullptr);
    if (!loaded_) { diagnostic = "Skeleton model was not loaded."; return false; }
    const std::size_t clipIndex = static_cast<std::size_t>(clipId);
    if (clipIndex >= clips_.size()) { diagnostic = "Skeleton combat clip index is invalid."; return false; }
    const Clip& clip = clips_[clipIndex];
    if (clip.channels.empty() || clip.duration <= 0.0f) { diagnostic = "Requested skinned clip is not mapped."; return false; }
    if (blend && (!std::isfinite(blend->timeSeconds) || !std::isfinite(blend->weight) ||
        blend->weight < 0.0f || blend->weight > 1.0f ||
        static_cast<std::size_t>(blend->clip) >= clips_.size() ||
        clips_[static_cast<std::size_t>(blend->clip)].channels.empty() ||
        clips_[static_cast<std::size_t>(blend->clip)].duration <= 0.0f))
    {
        diagnostic = "PBR clip blend requires a mapped clip, finite time and weight in [0,1].";
        return false;
    }
    const auto sample = [&](const Clip& clip, float timeSeconds) {
        std::vector<Node> pose = nodes_;
        const float time = clip.loops
            ? std::fmod(std::max(timeSeconds, 0.0f), clip.duration)
            : std::clamp(timeSeconds, 0.0f, clip.duration);
        for (const Channel& channel : clip.channels)
        {
            if (channel.node >= pose.size() || channel.times.empty()) continue;
            const auto upper = std::upper_bound(channel.times.begin(), channel.times.end(), time);
            const std::size_t next = upper == channel.times.end()
                ? (clip.loops ? 0u : channel.times.size() - 1u)
                : static_cast<std::size_t>(upper - channel.times.begin());
            const std::size_t previous = next == 0u ? channel.times.size() - 1u : next - 1u;
            const float previousTime = channel.times[previous];
            const float nextTime = next == 0u ? clip.duration : channel.times[next];
            const float sampledTime = next == 0u && time < previousTime ? time + clip.duration : time;
            const float fraction = nextTime > previousTime ? std::clamp((sampledTime - previousTime) / (nextTime - previousTime), 0.0f, 1.0f) : 0.0f;
            const auto& a = channel.values[previous];
            const auto& b = channel.values[next];
            if (channel.path == Channel::Path::Rotation) pose[channel.node].rotation = Nlerp({a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, fraction);
            else
            {
                const Vec3 value{a[0] + (b[0] - a[0]) * fraction, a[1] + (b[1] - a[1]) * fraction, a[2] + (b[2] - a[2]) * fraction};
                if (channel.path == Channel::Path::Translation) pose[channel.node].translation = value;
                else pose[channel.node].scale = value;
            }
        }
        return pose;
    };
    // Select endpoint samples directly to retain byte-exact legacy poses.
    std::vector<Node> pose = blend && blend->weight == 1.0f
        ? sample(clips_[static_cast<std::size_t>(blend->clip)], blend->timeSeconds)
        : sample(clip, timeSeconds);
    if (blend && blend->weight > 0.0f && blend->weight < 1.0f)
    {
        const auto target = sample(clips_[static_cast<std::size_t>(blend->clip)], blend->timeSeconds);
        const float weight = blend->weight;
        const auto lerp = [weight](Vec3 a, Vec3 b) {
            return Vec3{a.x+(b.x-a.x)*weight,a.y+(b.y-a.y)*weight,a.z+(b.z-a.z)*weight};
        };
        for (std::size_t i = 0; i < pose.size(); ++i)
        {
            pose[i].translation = lerp(pose[i].translation, target[i].translation);
            pose[i].scale = lerp(pose[i].scale, target[i].scale);
            pose[i].rotation = Nlerp(pose[i].rotation, target[i].rotation, weight);
        }
    }
    if(!ApplyAdditiveNodeRotations(pose,additiveNodeRotations,diagnostic))return false;
    std::vector<Matrix> globals(pose.size());
    std::vector<bool> computed(pose.size(), false);
    const auto resolveGlobal = [&pose, &globals, &computed](auto&& self, std::size_t node) -> Matrix {
        if (computed[node]) return globals[node];
        Matrix local = LocalMatrix(pose[node].translation, pose[node].rotation, pose[node].scale);
        globals[node] = pose[node].parent < 0 ? local : Multiply(self(self, static_cast<std::size_t>(pose[node].parent)), local);
        computed[node] = true;
        return globals[node];
    };
    std::vector<Matrix> skinMatrices(joints_.size());
    // The player solved-pose path already uses this exact transport. Generic
    // clip/PBR actors can share its per-joint factors without changing the
    // per-influence arithmetic or rejecting unused singular joints early.
    std::vector<detail::SkinNormalTransport> normalTransports(joints_.size());
    for (std::size_t i = 0u; i < joints_.size(); ++i)
    {
        if (joints_[i] >= pose.size()) { diagnostic = "Skeleton joint node is invalid."; return false; }
        Matrix inverse{};
        std::memcpy(inverse.m.data(), inverseBindMatrices_.data() + i * 16u, sizeof(float) * 16u);
        skinMatrices[i] = Multiply(resolveGlobal(resolveGlobal, joints_[i]), inverse);
        normalTransports[i]=detail::MakeSkinNormalTransport(skinMatrices[i].m);
    }
    if(work){work->vertices=vertices_.size();work->joints=joints_.size();}
    animationScope.Complete();
    SkinWorkScope vertexScope(work?&work->vertexNanoseconds:nullptr);
    // Skin each source vertex once. Legacy non-indexed consumers expand this
    // result afterwards; indexed PBR consumers retain the unique stream.
    skinnedUniqueVertices_.resize(vertices_.size());
    if (outputTangents) outputTangents->resize(vertices_.size());
    for (std::size_t sourceIndex = 0u; sourceIndex < vertices_.size(); ++sourceIndex)
    {
        const SourceVertex& source = vertices_[sourceIndex];
        Vec3 position{};
        Vec3 normal{};
        Vec3 tangent{};
        Vec3 bitangent{};
        const Vec3 sourceBitangent = outputTangents
            ? Scale(Cross(source.normal, source.tangent), source.tangentSign) : Vec3{};
        for (std::size_t influence = 0u; influence < 4u; ++influence)
        {
            const float weight = source.weights[influence];
            const std::size_t joint = source.joints[influence];
            if (weight <= 0.00001f || joint >= skinMatrices.size()) continue;
            const Vec3 transformedPosition = TransformPoint(skinMatrices[joint], source.position);
            Vec3 transformedNormal{};
            if (!detail::ApplySkinNormalTransport(normalTransports[joint],source.normal.x,source.normal.y,source.normal.z,
                                                  transformedNormal.x,transformedNormal.y,transformedNormal.z))
            {
                diagnostic = "Skinned model produced a non-invertible normal transform.";
                return false;
            }
            position.x += transformedPosition.x * weight; position.y += transformedPosition.y * weight; position.z += transformedPosition.z * weight;
            normal.x += transformedNormal.x * weight; normal.y += transformedNormal.y * weight; normal.z += transformedNormal.z * weight;
            if (outputTangents)
            {
                tangent = Add(tangent, Scale(TransformVector(skinMatrices[joint], source.tangent), weight));
                bitangent = Add(bitangent, Scale(TransformVector(skinMatrices[joint], sourceBitangent), weight));
            }
        }
        normal = Normalise(normal);
        skinnedUniqueVertices_[sourceIndex] = {{position.x, position.y, position.z, 1.0f}, {normal.x, normal.y, normal.z, 0.0f}};
        if (outputTangents)
        {
            tangent = Subtract(tangent, Scale(normal, Dot(normal, tangent)));
            if (Length(tangent) <= 0.00001f)
                tangent = Cross(std::abs(normal.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f}
                                                         : Vec3{1.0f, 0.0f, 0.0f}, normal);
            tangent = Normalise(tangent);
            for (const float value : {position.x, position.y, position.z,
                                      normal.x, normal.y, normal.z,
                                      tangent.x, tangent.y, tangent.z,
                                      bitangent.x, bitangent.y, bitangent.z})
                if (!std::isfinite(value))
                {
                    diagnostic = "PBR clip skinning produced a non-finite vertex frame.";
                    return false;
                }
            // A reflected joint palette reverses the frame even though the
            // authored tangent sign is unchanged. Recover handedness from the
            // deformed bitangent instead of assuming orientation preservation.
            const float orientation = Dot(Cross(normal, tangent), bitangent);
            const float sign = std::abs(orientation) <= 0.00000001f
                ? source.tangentSign : (orientation < 0.0f ? -1.0f : 1.0f);
            (*outputTangents)[sourceIndex] = {{tangent.x, tangent.y, tangent.z, sign}};
        }
    }

    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::SkinTextured(SkinnedClip clipId,
                                      float timeSeconds,
                                      std::vector<TexturedSkinnedRtVertex>& output,
                                      std::string& diagnostic,
                                      const std::span<const SkinnedNodeRotation> additiveNodeRotations, SkinWorkMetrics* work) const
{
    if (!hasTexcoords_)
    {
        diagnostic = "Skinned model has no TEXCOORD_0 stream.";
        return false;
    }
    if (!Skin(clipId, timeSeconds, texturedSkinScratch_, diagnostic, additiveNodeRotations, work)) return false;
    SkinWorkScope copyScope(work?&work->copyNanoseconds:nullptr);
    output.resize(texturedSkinScratch_.size());
    for (std::size_t outputIndex = 0u; outputIndex < output.size(); ++outputIndex)
    {
        const SkinnedRtVertex& source = texturedSkinScratch_[outputIndex];
        TexturedSkinnedRtVertex& destination = output[outputIndex];
        std::copy(std::begin(source.position), std::end(source.position), std::begin(destination.position));
        std::copy(std::begin(source.normal), std::end(source.normal), std::begin(destination.normal));
        const auto& uv = vertices_[expandedIndices_[outputIndex]].texcoord;
        destination.texcoord[0] = uv[0];
        destination.texcoord[1] = uv[1];
        destination.texcoord[2] = 0.0f;
        destination.texcoord[3] = 0.0f;
    }
    if(work){work->copyBytes+=output.size()*sizeof(output.front());++work->copies;}
    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::SkinUniqueTextured(const SkinnedClip clipId,
                                          const float timeSeconds,
                                          std::vector<TexturedSkinnedRtVertex>& output,
                                          std::string& diagnostic, SkinWorkMetrics* work) const
{
    if (!hasTexcoords_)
    {
        diagnostic = "Skinned model has no TEXCOORD_0 stream.";
        return false;
    }
    if(work)*work={};
    if (!SkinUniqueGeometry(clipId, timeSeconds, diagnostic, {}, nullptr, nullptr, work)) return false;
    CopyUniqueTextured(output,work);
    diagnostic.clear();
    return true;
}

void SkinnedMeshAsset::CopyUniqueTextured(std::vector<TexturedSkinnedRtVertex>& output, SkinWorkMetrics* work) const
{
    SkinWorkScope copyScope(work?&work->copyNanoseconds:nullptr);
    output.resize(skinnedUniqueVertices_.size());
    for (std::size_t sourceIndex = 0u; sourceIndex < output.size(); ++sourceIndex)
    {
        const SkinnedRtVertex& source = skinnedUniqueVertices_[sourceIndex];
        TexturedSkinnedRtVertex& destination = output[sourceIndex];
        std::copy(std::begin(source.position), std::end(source.position),
                  std::begin(destination.position));
        std::copy(std::begin(source.normal), std::end(source.normal),
                  std::begin(destination.normal));
        destination.texcoord[0] = vertices_[sourceIndex].texcoord[0];
        destination.texcoord[1] = vertices_[sourceIndex].texcoord[1];
        destination.texcoord[2] = 0.0f;
        destination.texcoord[3] = 0.0f;
    }
    if(work){work->copyBytes+=output.size()*sizeof(output.front());++work->copies;}
}

bool SkinnedMeshAsset::SkinUniquePbr(SkinnedClip clip, float time,
    std::vector<TexturedSkinnedRtVertex>& output,
    std::vector<SkinnedPbrTangent>& tangents, std::string& diagnostic,
    std::span<const SkinnedNodeRotation> additiveNodeRotations, const SkinnedClipBlend* blend, SkinWorkMetrics* work) const
{
    if(work)*work={};
    output.clear();
    tangents.clear();
    if (!hasTexcoords_ || !hasTangents_ || !std::isfinite(time))
    {
        diagnostic = "PBR clip skinning requires UVs, tangents and finite time.";
        return false;
    }
    if (!SkinUniqueGeometry(clip, time, diagnostic, additiveNodeRotations, &tangents, blend, work))
    {
        tangents.clear();
        return false;
    }
    CopyUniqueTextured(output,work);
    return true;
}

bool SkinnedMeshAsset::SkinPlayerUniqueTextured(
    const SkinnedClip clipId,
    const float timeSeconds,
    const SkinnedArmIkTarget& leftArm,
    const SkinnedArmIkTarget& rightArm,
    std::vector<TexturedSkinnedRtVertex>& output,
    std::vector<SkinnedPbrTangent>& outputTangents,
    SkinnedPlayerSockets& sockets,
    std::string& diagnostic) const
{
    SkinnedPlayerPose pose;
    if (!EvaluatePlayerPose(clipId, timeSeconds, leftArm, rightArm, pose, diagnostic) ||
        !SkinPlayerPoseUniqueTextured(pose, output, outputTangents, diagnostic))
    {
        output.clear();
        outputTangents.clear();
        sockets = {};
        return false;
    }
    sockets = pose.Sockets();
    return true;
}

bool SkinnedMeshAsset::EvaluatePlayerPose(
    const SkinnedClip clipId, const float timeSeconds,
    const SkinnedArmIkTarget& leftArm, const SkinnedArmIkTarget& rightArm,
    SkinnedPlayerPose& outputPose, std::string& diagnostic,
    const float plantedPelvisDropMetres, const float crouchPelvisDropMetres,
    const SkinnedPlayerDodgePose dodge) const
{
    if (!outputPose.data_) outputPose.data_ = std::make_unique<SkinnedPlayerPoseData>();
    auto& solved = *outputPose.data_;
    solved.rig.reset();
    solved.skinMatrices.clear();
    solved.normalTransports.clear();
    solved.sockets = {};
    auto& sockets = solved.sockets;
    if (!loaded_ || !hasTexcoords_ || !hasTangents_)
    {
        diagnostic = "Textured PBR player model was not loaded.";
        return false;
    }
    if (!std::isfinite(timeSeconds))
    {
        diagnostic = "Player pose time is not finite.";
        return false;
    }
    if (!std::isfinite(plantedPelvisDropMetres) || plantedPelvisDropMetres < 0.0f ||
        plantedPelvisDropMetres > kMaximumPlayerPelvisDropMetres)
    {
        diagnostic = "Player planted pelvis drop is outside the finite admitted range.";
        return false;
    }
    if (plantedPelvisDropMetres > 0.0f && clipId != SkinnedClip::Idle)
    {
        diagnostic = "Planted player stance requires the stationary Idle clip.";
        return false;
    }
    if (!std::isfinite(crouchPelvisDropMetres) || crouchPelvisDropMetres < 0.0f ||
        crouchPelvisDropMetres > kMaximumPlayerCrouchPelvisDropMetres ||
        (crouchPelvisDropMetres > 0.0f &&
         (plantedPelvisDropMetres > 0.0f ||
          (clipId != SkinnedClip::Idle && clipId != SkinnedClip::Walking))))
    {
        diagnostic = "Player crouch requires a finite admitted drop, Idle/Walking and no planted stance.";
        return false;
    }
    if (!ValidPlayerDodgePose(dodge) || (dodge.weight > 0.0f &&
        (plantedPelvisDropMetres > 0.0f || crouchPelvisDropMetres > 0.0f ||
         (clipId != SkinnedClip::Idle && clipId != SkinnedClip::Walking))))
    {
        diagnostic = "Player dodge requires a finite bounded direction/weight, Idle/Walking and no grounded drop.";
        return false;
    }
    const auto finiteArm = [](const SkinnedArmIkTarget& arm) {
        if (!std::isfinite(arm.preferredElbowFlexionRadians) ||
            arm.preferredElbowFlexionRadians < 0.0f ||
            arm.preferredElbowFlexionRadians > 0.7853981634f ||
            !std::isfinite(arm.poseWeight) || arm.poseWeight < 0.0f ||
            arm.poseWeight > 1.0f) return false;
        for (const float value : arm.target) if (!std::isfinite(value)) return false;
        for (const float value : arm.pole) if (!std::isfinite(value)) return false;
        if (arm.shoulderTargetEnabled)
            for (const float value : arm.shoulder) if (!std::isfinite(value)) return false;
        if (arm.handOrientationTargetEnabled)
            for (const float value : arm.handOrientation) if (!std::isfinite(value)) return false;
        return true;
    };
    if (!finiteArm(leftArm) || !finiteArm(rightArm))
    {
        diagnostic = "Player IK target is not finite or elbow flexion is outside [0, pi/4].";
        return false;
    }
    const std::size_t clipIndex = static_cast<std::size_t>(clipId);
    if (clipIndex >= clips_.size() || clips_[clipIndex].channels.empty() ||
        clips_[clipIndex].duration <= 0.0f)
    {
        diagnostic = "Requested player locomotion clip is not mapped.";
        return false;
    }

    const Clip& clip = clips_[clipIndex];
    std::vector<Node> pose = nodes_;
    const float time = clip.loops
        ? std::fmod(std::max(timeSeconds, 0.0f), clip.duration)
        : std::clamp(timeSeconds, 0.0f, clip.duration);
    for (const Channel& channel : clip.channels)
    {
        if (channel.node >= pose.size() || channel.times.empty()) continue;
        const auto upper = std::upper_bound(channel.times.begin(), channel.times.end(), time);
        const std::size_t next = upper == channel.times.end()
            ? (clip.loops ? 0u : channel.times.size() - 1u)
            : static_cast<std::size_t>(upper - channel.times.begin());
        const std::size_t previous = next == 0u ? channel.times.size() - 1u : next - 1u;
        const float previousTime = channel.times[previous];
        const float nextTime = next == 0u ? clip.duration : channel.times[next];
        const float sampledTime = next == 0u && time < previousTime ? time + clip.duration : time;
        const float fraction = nextTime > previousTime
            ? std::clamp((sampledTime - previousTime) / (nextTime - previousTime), 0.0f, 1.0f)
            : 0.0f;
        const auto& a = channel.values[previous];
        const auto& b = channel.values[next];
        if (channel.path == Channel::Path::Rotation)
        {
            pose[channel.node].rotation = Nlerp(
                {a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, fraction);
        }
        else
        {
            const Vec3 value{a[0] + (b[0] - a[0]) * fraction,
                             a[1] + (b[1] - a[1]) * fraction,
                             a[2] + (b[2] - a[2]) * fraction};
            if (channel.path == Channel::Path::Translation) pose[channel.node].translation = value;
            else pose[channel.node].scale = value;
        }
    }

    std::vector<Matrix> globals(pose.size());
    std::vector<bool> computed(pose.size(), false);
    const auto resolveGlobal = [&pose, &globals, &computed](auto&& self,
                                                            const std::size_t node) -> Matrix {
        if (computed[node]) return globals[node];
        const Matrix local = LocalMatrix(pose[node].translation, pose[node].rotation,
                                         pose[node].scale);
        globals[node] = pose[node].parent < 0
            ? local
            : Multiply(self(self, static_cast<std::size_t>(pose[node].parent)), local);
        computed[node] = true;
        return globals[node];
    };
    for (std::size_t node = 0u; node < pose.size(); ++node)
        resolveGlobal(resolveGlobal, node);

    const auto findNode = [this](const std::string_view name) -> std::size_t {
        const auto found = std::find_if(nodes_.begin(), nodes_.end(), [name](const Node& node) {
            return node.name == name;
        });
        return found == nodes_.end() ? nodes_.size()
                                     : static_cast<std::size_t>(found - nodes_.begin());
    };
    const std::size_t hipsNode = findNode("Hips");
    const auto isDescendant = [&pose](std::size_t node, const std::size_t ancestor) {
        while (node < pose.size())
        {
            if (node == ancestor) return true;
            const int parent = pose[node].parent;
            if (parent < 0) break;
            node = static_cast<std::size_t>(parent);
        }
        return false;
    };
    const auto dodgeOffset = PlayerDodgeTorsoOffset(dodge);
    const float pelvisDrop = plantedPelvisDropMetres + crouchPelvisDropMetres - dodgeOffset[1];
    if (pelvisDrop > 0.0f)
    {
        const std::array<std::array<std::size_t, 3u>, 2u> legs{{
            {{findNode("LeftUpLeg"), findNode("LeftLeg"), findNode("LeftFoot")}},
            {{findNode("RightUpLeg"), findNode("RightLeg"), findNode("RightFoot")}}}};
        if (hipsNode >= globals.size())
        {
            diagnostic = "Planted player stance requires the Hips root.";
            return false;
        }
        for (const auto& leg : legs)
            if (leg[0] >= globals.size() || leg[1] >= globals.size() || leg[2] >= globals.size() ||
                !isDescendant(leg[0], hipsNode) || !isDescendant(leg[1], leg[0]) ||
                !isDescendant(leg[2], leg[1]))
            {
                diagnostic = "Planted player stance requires both hierarchical thigh/shin/foot chains.";
                return false;
            }
        // Translate the whole pelvis/torso, then articulate each leg back to
        // its original ankle. Foot descendants retain the authored transforms
        // exactly. No shoulder-only shift, bone stretch or boot translation.
        const auto authoredGlobals = globals;
        for (std::size_t node = 0u; node < globals.size(); ++node)
            if (isDescendant(node, hipsNode))
            {
                globals[node].m[13] -= pelvisDrop;
                globals[node].m[12] += dodgeOffset[0];
                globals[node].m[14] += dodgeOffset[2] - plantedPelvisDropMetres * kPlayerPlantedPelvisSetbackPerDrop;
            }
        const auto position = [](const Matrix& m) { return Vec3{m.m[12], m.m[13], m.m[14]}; };
        for (std::size_t side = 0u; side < legs.size(); ++side)
        {
            const auto& leg = legs[side];
            const Vec3 hip = position(globals[leg[0]]);
            const Vec3 originalKnee = position(globals[leg[1]]);
            const Vec3 originalFoot = position(globals[leg[2]]);
            // Continuous leading-foot bias avoids a side-switch discontinuity
            // when the player turns aim during an already accepted world dodge.
            const float bias = std::clamp(dodge.modelX + .5f*dodge.modelZ, -1.0f, 1.0f);
            const float step = .04f*dodge.weight*(1.0f+(side==0u?bias:-bias));
            const Vec3 ankleOffset{dodge.modelX*step,0.0f,dodge.modelZ*step};
            const Vec3 plantedFoot = Add(position(authoredGlobals[leg[2]]),ankleOffset);
            const float thigh = Length(Subtract(originalKnee, hip));
            const float shin = Length(Subtract(originalFoot, originalKnee));
            const Vec3 request = Subtract(plantedFoot, hip);
            const float distance = Length(request);
            if (thigh < 0.0001f || shin < 0.0001f || distance <= std::abs(thigh - shin) ||
                distance >= thigh + shin)
            {
                diagnostic = "Planted player stance cannot reach an ankle without changing leg length.";
                return false;
            }
            const Vec3 direction = Normalise(request);
            // The imported player is +Z forward. A supported squat opens the
            // knees outward while both feet retain their exact clip pose.
            // A moving ankle can rise above the deeply lowered hip. Give the
            // crouch bend an upward component so the knee (and its weighted
            // cloth/shin surface) folds above the contact plane, not below it.
            // The separately admitted rescue recipe stays byte-identical.
            const Vec3 pole{side == 0u ? 1.0f : -1.0f,
                            crouchPelvisDropMetres > 0.0f ? 1.0f : dodge.weight*.35f, 1.0f};
            Vec3 projectedPole = Subtract(pole, Scale(direction, Dot(pole, direction)));
            if (crouchPelvisDropMetres > 0.0f || dodge.weight > 0.0f)
            {
                // Retain the animated knee direction at crouch onset; blend
                // towards the bounded squat pole as the torso lowers. This
                // avoids snapping a moving knee to the rescue pose at epsilon.
                const Vec3 authoredBend = Subtract(Subtract(originalKnee, hip),
                    Scale(direction, Dot(Subtract(originalKnee, hip), direction)));
                if (Length(authoredBend) > 0.0001f && Length(projectedPole) > 0.0001f)
                {
                    const float blend = crouchPelvisDropMetres > 0.0f
                        ? std::clamp(crouchPelvisDropMetres / 0.3f, 0.0f, 1.0f) : dodge.weight;
                    projectedPole = Add(Scale(Normalise(authoredBend), 1.0f - blend),
                                        Scale(Normalise(projectedPole), blend));
                }
            }
            if (Length(projectedPole) < 0.0001f)
            {
                const Vec3 fallback = std::abs(direction.y) < 0.9f
                    ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
                projectedPole = Subtract(fallback, Scale(direction, Dot(fallback, direction)));
            }
            const Vec3 bend = Normalise(projectedPole);
            const float adjacent = (thigh * thigh - shin * shin + distance * distance) /
                (2.0f * distance);
            const float height = std::sqrt(std::max(thigh * thigh - adjacent * adjacent, 0.0f));
            const Vec3 knee = Add(hip, Add(Scale(direction, adjacent), Scale(bend, height)));
            const Matrix upperDelta = RotationAroundPoint(
                FromToRotation(Subtract(originalKnee, hip), Subtract(knee, hip)), hip);
            const Matrix lowerDelta = Multiply(
                LocalMatrix(Subtract(knee, originalKnee), {}, {1.0f, 1.0f, 1.0f}),
                RotationAroundPoint(FromToRotation(Subtract(originalFoot, originalKnee),
                                                   Subtract(plantedFoot, knee)), originalKnee));
            for (std::size_t node = 0u; node < globals.size(); ++node)
            {
                if (isDescendant(node, leg[2])) {
                    globals[node] = authoredGlobals[node];
                    globals[node].m[12] += ankleOffset.x;
                    globals[node].m[14] += ankleOffset.z;
                }
                else if (isDescendant(node, leg[1])) globals[node] = Multiply(lowerDelta, globals[node]);
                else if (isDescendant(node, leg[0])) globals[node] = Multiply(upperDelta, globals[node]);
            }
            for (std::size_t joint = 0u; joint < leg.size(); ++joint)
                (side == 0u ? sockets.leftLeg : sockets.rightLeg)[joint] = globals[leg[joint]].m;
        }
    }
    if (hipsNode < globals.size()) sockets.hips = globals[hipsNode].m;
    const auto solveArm = [&globals, &findNode, &isDescendant, this, &diagnostic](
        const char* upperName,
        const char* lowerName,
        const char* handName,
        const char* gripName,
        const SkinnedArmIkTarget& arm,
        SkinnedNodeTransform& handSocket,
        SkinnedNodeTransform& gripSocket) {
        const std::size_t upperNode = findNode(upperName);
        const std::size_t lowerNode = findNode(lowerName);
        const std::size_t handNode = findNode(handName);
        const std::size_t gripNode = findNode(gripName);
        if (upperNode >= nodes_.size() || lowerNode >= nodes_.size() ||
            handNode >= nodes_.size() || gripNode >= nodes_.size() ||
            !isDescendant(gripNode, handNode))
        {
            diagnostic = std::string("Player rig is missing required arm bones: ") +
                         upperName + "/" + lowerName + "/" + handName +
                         "/" + gripName;
            return false;
        }
        if (arm.poseWeight <= 0.0f)
        {
            // A fully released hand returns exactly to the imported animation;
            // it must not be redirected toward an unseen Grip target.
            handSocket = globals[handNode].m;
            gripSocket = globals[gripNode].m;
            return true;
        }
        Vec3 shoulder{globals[upperNode].m[12], globals[upperNode].m[13], globals[upperNode].m[14]};
        if (arm.shoulderTargetEnabled)
        {
            const Vec3 shoulderTarget{arm.shoulder[0], arm.shoulder[1], arm.shoulder[2]};
            const Vec3 shoulderDelta = Subtract(shoulderTarget, shoulder);
            const Matrix shoulderTranslation = LocalMatrix(
                shoulderDelta, Quat{}, Vec3{1.0f, 1.0f, 1.0f});
            for (std::size_t node = 0u; node < globals.size(); ++node)
                if (isDescendant(node, upperNode))
                    globals[node] = Multiply(shoulderTranslation, globals[node]);
            shoulder = shoulderTarget;
        }
        const Vec3 originalElbow{globals[lowerNode].m[12], globals[lowerNode].m[13], globals[lowerNode].m[14]};
        const Vec3 originalHand{globals[handNode].m[12], globals[handNode].m[13], globals[handNode].m[14]};
        const Matrix originalHandGlobal = globals[handNode];
        const float bindUpperLength = std::max(Length(Subtract(originalElbow, shoulder)), 0.0001f);
        const float bindLowerLength = std::max(Length(Subtract(originalHand, originalElbow)), 0.0001f);
        const Vec3 target{arm.target[0], arm.target[1], arm.target[2]};
        const Vec3 requestedTarget = Add(originalHand,
            Scale(Subtract(target, originalHand), arm.poseWeight));
        const Vec3 request = Subtract(requestedTarget, shoulder);
        const float requestedDistance = Length(request);
        const Vec3 direction = Normalise(request);
        // The authored Meshy arm is slightly shorter than the established
        // first-person grip envelope. Bounded uniform chain stretch retains
        // the two-bone solve and reaches gameplay-owned sockets without moving
        // sword/lantern authority into the renderer.
        const float flexion = arm.preferredElbowFlexionRadians;
        // Preserve the exact old denominator for the default pose. A positive
        // carry allowance uses cosine-law reach at the requested bend, not a
        // target offset or a change to the signed two-bone solution below.
        const float preferredReach = flexion == 0.0f
            ? bindUpperLength + bindLowerLength
            : std::sqrt(bindUpperLength * bindUpperLength + bindLowerLength * bindLowerLength +
                        2.0f * bindUpperLength * bindLowerLength * std::cos(flexion));
        const float chainStretch = std::clamp(requestedDistance / preferredReach, 1.0f, 1.75f);
        const float upperLength = bindUpperLength * chainStretch;
        const float lowerLength = bindLowerLength * chainStretch;
        const float solvedDistance = std::clamp(requestedDistance,
                                                std::abs(upperLength - lowerLength) + 0.00001f,
                                                upperLength + lowerLength - 0.00001f);
        const Vec3 solvedHand = Add(shoulder, Scale(direction, solvedDistance));
        const Vec3 authoredPole{arm.pole[0], arm.pole[1], arm.pole[2]};
        Vec3 projectedPole = Subtract(
            authoredPole, Scale(direction, Dot(authoredPole, direction)));
        // The gameplay pole is a stable down-and-out direction, not a moving
        // world point. Projecting that constant direction into the arm plane
        // makes the forearm enter from the lower corner like a conventional
        // first-person viewmodel. Retain a deterministic outside fallback for
        // the mathematically degenerate parallel case.
        if (Length(projectedPole) < 0.08f)
        {
            const Vec3 outsideDown{
                shoulder.x < 0.0f ? -1.0f : 1.0f, -1.0f, 0.0f};
            projectedPole = Subtract(
                outsideDown, Scale(direction, Dot(outsideDown, direction)));
        }
        const Vec3 pole = Normalise(projectedPole);
        const float adjacent = std::clamp(
            (upperLength * upperLength + solvedDistance * solvedDistance -
             lowerLength * lowerLength) / (2.0f * solvedDistance),
            // A longer forearm can fold the elbow behind the shoulder along
            // this axis. Preserve the signed projection and both bone lengths.
            -upperLength, upperLength);
        const float height = std::sqrt(std::max(
            upperLength * upperLength - adjacent * adjacent, 0.0f));
        const Vec3 solvedElbow = Add(Add(shoulder, Scale(direction, adjacent)),
                                     Scale(pole, height));

        const Vec3 originalUpperDirection = Subtract(originalElbow, shoulder);
        const Matrix upperDelta = Multiply(
            RotationAroundPoint(
                FromToRotation(originalUpperDirection,
                               Subtract(solvedElbow, shoulder)), shoulder),
            ScaleAlongAxisAroundPoint(originalUpperDirection, chainStretch, shoulder));
        for (std::size_t node = 0u; node < globals.size(); ++node)
        {
            if (isDescendant(node, upperNode) &&
                !isDescendant(node, lowerNode))
                globals[node] = Multiply(upperDelta, globals[node]);
        }

        // Resolve the forearm directly from the shoulder-translated bind pose
        // instead of inheriting the upper arm's axial scale and then applying
        // a second non-uniform scale. The old compounded map sheared both
        // forearm/hand subtrees through the near plane when wall retraction
        // folded the elbow back toward the player.
        const Vec3 originalLowerDirection = Subtract(originalHand, originalElbow);
        const float lowerStretch = lowerLength /
            std::max(Length(originalLowerDirection), 0.0001f);
        const Matrix lowerRotateScale = Multiply(
            RotationAroundPoint(
                FromToRotation(originalLowerDirection,
                               Subtract(solvedHand, solvedElbow)), originalElbow),
            ScaleAlongAxisAroundPoint(
                originalLowerDirection, lowerStretch, originalElbow));
        const Matrix lowerTranslation = LocalMatrix(
            Subtract(solvedElbow, originalElbow), Quat{},
            Vec3{1.0f, 1.0f, 1.0f});
        const Matrix lowerDelta = Multiply(lowerTranslation, lowerRotateScale);
        for (std::size_t node = 0u; node < globals.size(); ++node)
        {
            if (isDescendant(node, lowerNode) &&
                !isDescendant(node, handNode))
                globals[node] = Multiply(lowerDelta, globals[node]);
        }

        Matrix desiredHand = arm.handOrientationTargetEnabled
            ? Matrix{arm.handOrientation}
            : Multiply(RigidRotation(lowerDelta),
                       RigidRotation(originalHandGlobal));
        if (arm.handOrientationTargetEnabled && arm.poseWeight < 1.0f)
            desiredHand = LocalMatrix({}, Nlerp(RotationQuaternion(originalHandGlobal),
                RotationQuaternion(desiredHand), arm.poseWeight), {1.0f, 1.0f, 1.0f});
        desiredHand = RigidRotation(desiredHand);
        desiredHand.m[12] = solvedHand.x;
        desiredHand.m[13] = solvedHand.y;
        desiredHand.m[14] = solvedHand.z;
        Matrix originalRigidHand = RigidRotation(originalHandGlobal);
        originalRigidHand.m[12] = originalHand.x;
        originalRigidHand.m[13] = originalHand.y;
        originalRigidHand.m[14] = originalHand.z;
        Matrix inverseOriginalHand = RotationTranspose(originalRigidHand);
        inverseOriginalHand.m[12] = -(
            inverseOriginalHand.m[0] * originalHand.x +
            inverseOriginalHand.m[4] * originalHand.y +
            inverseOriginalHand.m[8] * originalHand.z);
        inverseOriginalHand.m[13] = -(
            inverseOriginalHand.m[1] * originalHand.x +
            inverseOriginalHand.m[5] * originalHand.y +
            inverseOriginalHand.m[9] * originalHand.z);
        inverseOriginalHand.m[14] = -(
            inverseOriginalHand.m[2] * originalHand.x +
            inverseOriginalHand.m[6] * originalHand.y +
            inverseOriginalHand.m[10] * originalHand.z);
        const Matrix handDelta = Multiply(desiredHand, inverseOriginalHand);
        for (std::size_t node = 0u; node < globals.size(); ++node)
        {
            if (isDescendant(node, handNode))
                globals[node] = Multiply(handDelta, globals[node]);
        }
        handSocket = globals[handNode].m;
        gripSocket = globals[gripNode].m;
        return true;
    };

    // Preserve the audited anatomical chain names. The renderer maps this
    // +Z-forward model into the game with a proper 180-degree Y rotation, so
    // anatomical Left (+X in model space) arrives on gameplay left without
    // swapping hands or reflecting glove chirality.
    const std::size_t namedLeftUpper = findNode("LeftArm");
    const std::size_t namedRightUpper = findNode("RightArm");
    if (namedLeftUpper >= nodes_.size() || namedRightUpper >= nodes_.size())
    {
        diagnostic = "Player rig is missing required LeftArm/RightArm roots.";
        return false;
    }
    const bool leftSolved = solveArm(
        "LeftArm", "LeftForeArm", "LeftHand", "LeftGrip",
        leftArm, sockets.leftHand, sockets.leftGrip);
    const bool rightSolved = solveArm(
        "RightArm", "RightForeArm", "RightHand", "RightGrip",
        rightArm, sockets.rightHand, sockets.rightGrip);
    if (!leftSolved || !rightSolved)
        return false;

    auto& skinMatrices = solved.skinMatrices;
    skinMatrices.resize(joints_.size());
    solved.normalTransports.resize(joints_.size());
    for (std::size_t joint = 0u; joint < joints_.size(); ++joint)
    {
        if (joints_[joint] >= globals.size())
        {
            diagnostic = "Player rig joint node is invalid.";
            return false;
        }
        Matrix inverse{};
        std::memcpy(inverse.m.data(), inverseBindMatrices_.data() + joint * 16u,
                    sizeof(float) * 16u);
        skinMatrices[joint] = Multiply(globals[joints_[joint]], inverse);
        for (const auto value : skinMatrices[joint].m)
        {
            if (!std::isfinite(value))
            {
                diagnostic = "Player IK produced a non-finite joint palette.";
                return false;
            }
        }
        // Singular unused joints remain legal; only an admitted, positive
        // vertex influence consumes this transform and may reject it below.
        solved.normalTransports[joint] = detail::MakeSkinNormalTransport(skinMatrices[joint].m);
    }
    solved.rig = playerRigLayout_;
    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::ValidatePlayerSkinPose(const SkinnedPlayerPose& pose,
                                            std::string& diagnostic) const
{
    if (!loaded_ || !playerRigLayout_ || !hasTexcoords_ || !hasTangents_ || !pose.IsValid() ||
        pose.data_->skinMatrices.size() != joints_.size() ||
        pose.data_->normalTransports.size() != joints_.size())
    {
        diagnostic = "Player mesh or shared pose is not ready for skinning.";
        return false;
    }
    const auto& sourceRig = pose.data_->rig;
    if (sourceRig != playerRigLayout_ && sourceRig != compatiblePoseRig_.lock())
    {
        if (sourceRig->jointNames != playerRigLayout_->jointNames ||
            sourceRig->inverseBindMatrices != playerRigLayout_->inverseBindMatrices)
        {
            diagnostic = "Shared player pose requires exact joint order and inverse-bind agreement.";
            return false;
        }
        compatiblePoseRig_ = sourceRig;
    }
    return true;
}

template<class WriteVertex>
bool SkinnedMeshAsset::SkinBoundPlayerVertices(const SkinnedPlayerPose& pose, WriteVertex write,
                                              std::string& diagnostic) const
{
    const auto& skinMatrices = pose.data_->skinMatrices;
    for (std::size_t sourceIndex = 0u; sourceIndex < vertices_.size(); ++sourceIndex)
    {
        const SourceVertex& source = vertices_[sourceIndex];
        Vec3 position{};
        Vec3 normal{};
        Vec3 tangent{};
        for (std::size_t influence = 0u; influence < 4u; ++influence)
        {
            const float weight = source.weights[influence];
            const std::size_t joint = source.joints[influence];
            if (weight <= 0.00001f || joint >= skinMatrices.size()) continue;
            position = Add(position, Scale(TransformPoint(skinMatrices[joint], source.position), weight));
            Vec3 transformedNormal{};
            if (!detail::ApplySkinNormalTransport(pose.data_->normalTransports[joint],
                    source.normal.x, source.normal.y, source.normal.z,
                    transformedNormal.x, transformedNormal.y, transformedNormal.z))
            {
                diagnostic = "Player IK produced a non-invertible normal transform.";
                return false;
            }
            normal = Add(normal, Scale(transformedNormal, weight));
            tangent = Add(tangent, Scale(
                TransformVector(skinMatrices[joint], source.tangent), weight));
        }
        normal = Normalise(normal);
        tangent = Subtract(tangent, Scale(normal, Dot(normal, tangent)));
        if (Length(tangent) <= 0.00001f)
        {
            tangent = Cross(
                std::abs(normal.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f}
                                          : Vec3{1.0f, 0.0f, 0.0f},
                normal);
        }
        tangent = Normalise(tangent);
        for (const float value : {position.x, position.y, position.z,
                                  normal.x, normal.y, normal.z,
                                  tangent.x, tangent.y, tangent.z})
        {
            if (!std::isfinite(value))
            {
                diagnostic = "Shared player skinning produced a non-finite vertex.";
                return false;
            }
        }
        write(sourceIndex, source, position, normal, tangent);
    }

    diagnostic.clear();
    return true;
}

bool SkinnedMeshAsset::SkinPlayerPoseUniqueTextured(
    const SkinnedPlayerPose& pose, std::vector<TexturedSkinnedRtVertex>& output,
    std::vector<SkinnedPbrTangent>& outputTangents, std::string& diagnostic) const
{
    if (ValidatePlayerSkinPose(pose, diagnostic))
    {
        output.resize(vertices_.size());
        outputTangents.resize(vertices_.size());
        if (SkinBoundPlayerVertices(pose, [&](std::size_t index, const SourceVertex& source,
                                            const Vec3& position, const Vec3& normal, const Vec3& tangent) {
            output[index] = {{position.x, position.y, position.z, 1.0f},
                             {normal.x, normal.y, normal.z, 0.0f},
                             {source.texcoord[0], source.texcoord[1], 0.0f, 0.0f}};
            outputTangents[index] = {{tangent.x, tangent.y, tangent.z, source.tangentSign}};
        }, diagnostic)) return true;
    }
    output.clear();
    outputTangents.clear();
    return false;
}

bool SkinnedMeshAsset::SkinPlayerPoseStaticPbr(const SkinnedPlayerPose& pose,
                                             std::span<horde::vulkan::raytracing::StaticRtVertex> output,
                                             std::string& diagnostic) const
{
    if (!ValidatePlayerSkinPose(pose, diagnostic)) return false;
    if (output.size() != vertices_.size())
    {
        diagnostic = "Shared player pose does not match the static-PBR vertex count.";
        return false;
    }
    return SkinBoundPlayerVertices(pose, [&](std::size_t index, const SourceVertex& source,
                                            const Vec3& position, const Vec3& normal, const Vec3& tangent) {
        auto& vertex = output[index];
        vertex.position = {{position.x, position.y, position.z, 1.0f}};
        vertex.normal = {{normal.x, normal.y, normal.z, 0.0f}};
        vertex.tangent = {{tangent.x, tangent.y, tangent.z, source.tangentSign}};
    }, diagnostic);
}

} // namespace horde::scene
