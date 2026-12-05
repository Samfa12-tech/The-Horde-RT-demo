file(READ "${INPUT}" shader_hex HEX)
if(NOT DEFINED SYMBOL)
    set(SYMBOL kPathTrace)
endif()
file(SHA256 "${INPUT}" shader_hash)
string(REGEX REPLACE "(..)(..)(..)(..)" "    0x\\4\\3\\2\\1u,\n" shader_words "${shader_hex}")
string(SHA256 shader_words_hash "${shader_words}")
file(WRITE "${OUTPUT}"
    "#pragma once\n#include <cstdint>\n\nnamespace horde::vulkan::raytracing {\ninline constexpr const char ${SYMBOL}SpirvSha256[] = \"${shader_hash}\";\ninline constexpr const char ${SYMBOL}WordsSha256[] = \"${shader_words_hash}\";\ninline constexpr std::uint32_t ${SYMBOL}Spirv[] = {\n${shader_words}};\n}\n")
