#pragma once

#include "racemenu/IPluginInterface.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>

namespace RE
{
    class TESNPC;
}

// ABI-compatible string used by RaceMenu's FaceMorph interface (skee64).
class SKEEFixedString
{
public:
    SKEEFixedString() :
        m_internal(),
        m_hash(HashLower(m_internal.c_str(), m_internal.size()))
    {}

    SKEEFixedString(const char* a_str) :
        m_internal(a_str ? a_str : ""),
        m_hash(HashLower(m_internal.c_str(), m_internal.size()))
    {}

    SKEEFixedString(const std::string& a_str) :
        m_internal(a_str),
        m_hash(HashLower(m_internal.c_str(), m_internal.size()))
    {}

    [[nodiscard]] const char* c_str() const { return m_internal.c_str(); }
    [[nodiscard]] std::size_t GetHash() const { return m_hash; }

private:
    static std::size_t HashLower(const char* a_str, std::size_t a_count)
    {
        constexpr std::size_t kOffset = 14695981039346656037ULL;
        constexpr std::size_t kPrime = 1099511628211ULL;
        std::size_t value = kOffset;
        for (std::size_t i = 0; i < a_count; ++i) {
            value ^= static_cast<std::size_t>(std::tolower(static_cast<unsigned char>(a_str[i])));
            value *= kPrime;
        }
        return value;
    }

    std::string m_internal;
    std::size_t m_hash;
};

static_assert(sizeof(SKEEFixedString) == 0x28);

// Interfaz "FaceMorph" registrada por skee64 en InterfaceExchangeMessage.
// Orden de vtable verificado contra skee64.dll 0.5.0.0-beta (PDB):
// destructor, GetVersion, Revert, GetMorphValueByName, SetMorphValue.
class IFaceMorphInterface : public IPluginInterface
{
public:
    virtual float GetMorphValueByName(RE::TESNPC* a_npc, const SKEEFixedString& a_name) = 0;
    virtual void  SetMorphValue(RE::TESNPC* a_npc, const SKEEFixedString& a_name, float a_value) = 0;
};
