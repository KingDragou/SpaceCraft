#include <GLFW/glfw3.h>
#include <vector>
#include <unordered_map>
#include <glm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Buffers.h"

#ifndef BLOCK_HEADER
#define BLOCK_HEADER

enum BlockType {
    STONE,
    METAL,
    ICE,
    LAVA,
    CRYSTAL,
    CARBON, 
    REGOLITH,
    IRON_ORE,
    GOLD_ORE,
    URANIUM,
    SILICON,
    WATER_ICE,
    count
};

struct Block {
    glm::ivec3 position;
    BlockType block_type;
	

    Block(glm::ivec3 pos, BlockType btype) : position(pos), block_type(btype) {}
    Block() : position({ 0,0,0 }), block_type(STONE) {}
    ~Block() = default;

    glm::vec2 getTextureOffset() const {
        switch (block_type) {
        case STONE:     return glm::vec2(0.0f, 0.0f);
        case METAL:     return glm::vec2(0.25f, 0.0f);
        case ICE:       return glm::vec2(0.5f, 0.0f);
        case LAVA:      return glm::vec2(0.75f, 0.0f);
        case CRYSTAL:   return glm::vec2(0.0f, 0.25f);
        case CARBON:    return glm::vec2(0.25f, 0.25f);
        case REGOLITH:  return glm::vec2(0.5f, 0.25f);
        case IRON_ORE:  return glm::vec2(0.75f, 0.25f);
        case GOLD_ORE:  return glm::vec2(0.0f, 0.5f);
        case URANIUM:   return glm::vec2(0.25f, 0.5f);
        case SILICON:   return glm::vec2(0.5f, 0.5f);
        case WATER_ICE: return glm::vec2(0.75f, 0.5f);
        default:        return glm::vec2(0.0f, 0.0f);
        }
    }
};

struct BlockHash {
    std::size_t operator()(const glm::ivec3& pos) const {
        std::size_t hash = std::hash<int>{}(pos.x);
        hash ^= std::hash<int>{}(pos.y) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
        hash ^= std::hash<int>{}(pos.z) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
        return hash;
    }
};

#endif