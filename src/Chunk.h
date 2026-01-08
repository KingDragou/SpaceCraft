#pragma once
#include <GLFW/glfw3.h>
#include "Buffers.h"
#include "Block.h"
#include "Textures.h"
#include <glm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_map>
#include <vector>
#include <random>
#include <cmath>
#include <zlib/zlib.h>
#include <atomic>
#include <future>
#include <mutex>
#include <filesystem>

#ifndef CHNK_HEADER
#define CHNK_HEADER

enum attrib_idx{
    pos_idx,
    color_idx,
    tex_idx,
    pos_stride,
};

constexpr int CHUNK_SIZE = 64;
static constexpr const char* CHUNK_FILE_EXTENSION = ".chunk";
static constexpr const char* CHUNK_FILE_HEADER = "CHNK";
static constexpr size_t COMPRESSION_THRESHOLD = 64 * 1024; // 64KB threshold
static constexpr uint8_t COMPRESSION_FLAG = 0x80; // Flag to indicate compression in version byte
static constexpr uint8_t CHUNK_FILE_VERSION = 1;

struct Chunk {
    VertexBuffer* vbo = nullptr;
    VertexArray* vao = nullptr;
    IndexBuffer* ibo = nullptr;
    glm::ivec3 position;

    std::unordered_map<glm::ivec3, Block, BlockHash> blocks;
    bool dirty = true;
    bool meshReady = false;

    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    unsigned int vertexCount = 0;
    unsigned int indexCount = 0;

    std::atomic<bool> meshGenerationQueued{ false };
    std::atomic<bool> meshGenerationInProgress{ false };
    std::future<void> meshFuture;
    std::mutex meshMutex;

    Chunk(glm::ivec3 position) : position(position) {
        vao = new VertexArray();
        vbo = new VertexBuffer();
        ibo = new IndexBuffer();

        if (!vao || !vbo || !ibo) {
            std::cerr << "Failed to allocate buffer objects" << std::endl;
            return;
        }

        vao->Bind();
        vbo->Bind();
        ibo->Bind();

        vao->init_vert_attrib(pos_idx, 3, 8, 0);
        vao->init_vert_attrib(color_idx, 3, 8, 3);
        vao->init_vert_attrib(tex_idx, 2, 8, 6);

        vao->Unbind();
        vbo->Unbind();
        ibo->Unbind();
    }
    Chunk(const Chunk& other)
        : position(other.position),
        blocks(other.blocks),
        dirty(other.dirty),
        meshReady(other.meshReady),
        vertices(other.vertices),
        indices(other.indices),
        vertexCount(other.vertexCount),
        indexCount(other.indexCount)
    {
        vao = new VertexArray(*other.vao);
        vbo = new VertexBuffer(*other.vbo);
        ibo = new IndexBuffer(*other.ibo);
    }

    Chunk& operator=(const Chunk& other) {
        if (this == &other) return *this;

        delete vao;
        delete vbo;
        delete ibo;

        vao = new VertexArray(*other.vao);
        vbo = new VertexBuffer(*other.vbo);
        ibo = new IndexBuffer(*other.ibo);

        vertices = other.vertices;
        indices = other.indices;

        blocks = other.blocks;

        position = other.position;
        dirty = other.dirty;
        meshReady = other.meshReady;
        vertexCount = other.vertexCount;
        indexCount = other.indexCount;

        return *this;
    }

    ~Chunk() {
        delete vao;
        delete vbo;
        delete ibo;
    }

    glm::ivec3 neighborOffsets[6] = {
        glm::ivec3(0, 0, 1),   // Front (+z)
        glm::ivec3(0, 0, -1),  // Back (-z)
        glm::ivec3(0, 1, 0),   // Top (+y)
        glm::ivec3(0, -1, 0),  // Bottom (-y)
        glm::ivec3(1, 0, 0),   // Right (+x)
        glm::ivec3(-1, 0, 0)   // Left (-x)
    };

    void GenerateMesh() {
        auto start = std::chrono::high_resolution_clock::now();

        vertices.clear();
        indices.clear();
        vertexCount = 0;
        indexCount = 0;

        size_t blockCount = blocks.size();
        vertices.reserve(blockCount * 24);
        indices.reserve(blockCount * 36);

        GreedyMesh();

        meshReady = true;
        dirty = false;

        auto end = std::chrono::high_resolution_clock::now();
        std::cout << "GenerateMesh: " << std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count() << " ms\n";
        std::cout << std::endl;
    }

    void AddFaceToMesh(const glm::ivec3& pos, const glm::ivec2& size, int faceDir) {
        if (pos.x < 0 || pos.x >= CHUNK_SIZE ||
            pos.y < 0 || pos.y >= CHUNK_SIZE ||
            pos.z < 0 || pos.z >= CHUNK_SIZE) {
            return;
        }

        auto blockIt = blocks.find(pos);
        if (blockIt == blocks.end()) {
            return;
        }
        Block& block = blockIt->second;

        if (vertices.capacity() < vertices.size() + 32) {
            vertices.reserve(vertices.size() * 1.5 + 32);
        }
        if (indices.capacity() < indices.size() + 6) {
            indices.reserve(indices.size() * 1.5 + 6);
        }

        float x = pos.x;
        float y = pos.y;
        float z = pos.z;
        float w = size.x;
        float h = size.y;

        glm::vec3 blockColors[12] = {
            glm::vec3(0.3f, 0.3f, 0.3f),   // STONE - Gray
            glm::vec3(0.6f, 0.6f, 0.8f),   // METAL - Bluish Gray
            glm::vec3(0.8f, 0.9f, 1.0f),   // ICE - Light Blue
            glm::vec3(1.0f, 0.4f, 0.2f),   // LAVA - Orange-Red
            glm::vec3(1.0f, 0.2f, 1.0f),   // CRYSTAL - Bright Magenta
            glm::vec3(0.1f, 0.1f, 0.1f),   // CARBON - Very Dark Gray
            glm::vec3(0.7f, 0.7f, 0.6f),   // REGOLITH - Light Gray with slight yellow
            glm::vec3(0.6f, 0.3f, 0.1f),   // IRON_ORE - Rusty Brown
            glm::vec3(1.0f, 0.8f, 0.0f),   // GOLD_ORE - Gold
            glm::vec3(0.2f, 0.9f, 0.2f),   // URANIUM - Bright Green
            glm::vec3(0.8f, 0.8f, 0.8f),   // SILICON - White/Silver
            glm::vec3(0.6f, 0.8f, 1.0f)    // WATER_ICE - Lighter Blue
        };

        glm::vec3 color = blockColors[block.block_type];
        color = glm::clamp(color, glm::vec3(0.0f), glm::vec3(1.0f));

        float texStartU = 0.0f;
        float texStartV = 0.0f;
        float texEndU = float(w);
        float texEndV = float(h);

        unsigned int baseIndex = vertices.size() / 8;

        switch (faceDir) {
        case 0: // Front face (+z)
            vertices.insert(vertices.end(), {
                x,     y,     z + 1.0f, color.r, color.g, color.b, texStartU, texStartV,
                x + w, y,     z + 1.0f, color.r, color.g, color.b, texEndU,   texStartV,
                x + w, y + h, z + 1.0f, color.r, color.g, color.b, texEndU,   texEndV,
                x,     y + h, z + 1.0f, color.r, color.g, color.b, texStartU, texEndV
                });
            break;

        case 1: // Back face (-z)
            vertices.insert(vertices.end(), {
                x,     y,     z, color.r, color.g, color.b, texStartU, texStartV,
                x,     y + h, z, color.r, color.g, color.b, texStartU, texEndV,
                x + w, y + h, z, color.r, color.g, color.b, texEndU,   texEndV,
                x + w, y,     z, color.r, color.g, color.b, texEndU,   texStartV
                });
            break;

        case 2: // Top face (+y)
            vertices.insert(vertices.end(), {
                x,     y + 1.0f, z,     color.r, color.g, color.b, texStartU, texStartV,
                x,     y + 1.0f, z + h, color.r, color.g, color.b, texStartU, texEndV,
                x + w, y + 1.0f, z + h, color.r, color.g, color.b, texEndU,   texEndV,
                x + w, y + 1.0f, z,     color.r, color.g, color.b, texEndU,   texStartV
                });
            break;

        case 3: // Bottom face (-y)
            vertices.insert(vertices.end(), {
                x,     y, z,     color.r, color.g, color.b, texStartU, texStartV,
                x + w, y, z,     color.r, color.g, color.b, texEndU,   texStartV,
                x + w, y, z + h, color.r, color.g, color.b, texEndU,   texEndV,
                x,     y, z + h, color.r, color.g, color.b, texStartU, texEndV
                });
            break;

        case 4: // Right face (+x)
            vertices.insert(vertices.end(), {
                x + 1.0f, y,     z,     color.r, color.g, color.b, texStartU, texStartV,
                x + 1.0f, y,     z + w, color.r, color.g, color.b, texEndU,   texStartV,
                x + 1.0f, y + h, z + w, color.r, color.g, color.b, texEndU,   texEndV,
                x + 1.0f, y + h, z,     color.r, color.g, color.b, texStartU, texEndV
                });
            break;
        case 5: // Left face (-x)
            vertices.insert(vertices.end(), {
                x, y,     z,     color.r, color.g, color.b, texStartU, texStartV,
                x, y + h, z,     color.r, color.g, color.b, texStartU, texEndV,
                x, y + h, z + w, color.r, color.g, color.b, texEndU,   texEndV,
                x, y,     z + w, color.r, color.g, color.b, texEndU,   texStartV
                });
            break;
        }

        indices.insert(indices.end(), {
            baseIndex, baseIndex + 1, baseIndex + 2,
            baseIndex, baseIndex + 2, baseIndex + 3
            });

        vertexCount += 4;
        indexCount += 6;
    }

    void UpdateBuffers() {
        auto start = std::chrono::high_resolution_clock::now();
        if (vertices.empty() || indices.empty()) {
            std::cerr << "UpdateBuffers: No data to upload\n";
            return;
        }
        if (!meshReady) {
            std::cout << "UpdateBuffers: Mesh isn't ready\n";
            return;
        }

        std::cout << vertices.size() << " : " << indices.size() << '\n';
        vao->Bind();

        vbo->Bind();
        vbo->BufferData(vertices.size() * sizeof(float), vertices.data());

        ibo->Bind();
        ibo->BufferData(indices.size() * sizeof(unsigned int), indices.data());

        vao->Unbind();
        vbo->Unbind();
        ibo->Unbind();

        auto end = std::chrono::high_resolution_clock::now();
        std::cout << "UpdateBuffers: " << std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count() << " ms\n";
        std::cout << std::endl;
    }

    void AddBlock(glm::ivec3 pos, BlockType btype) {
        if (pos.x < 0 || pos.x >= CHUNK_SIZE ||
            pos.y < 0 || pos.y >= CHUNK_SIZE ||
            pos.z < 0 || pos.z >= CHUNK_SIZE)
            return;

        auto it = blocks.find(pos);
        if (it != blocks.end() && it->second.block_type == btype) {
            return;
        }

        Block block(pos, btype);
        blocks[pos] = block;
        dirty = true;
    }

    bool HasBlock(glm::ivec3 pos) {
        if (pos.x < 0 || pos.x >= CHUNK_SIZE ||
            pos.y < 0 || pos.y >= CHUNK_SIZE ||
            pos.z < 0 || pos.z >= CHUNK_SIZE) {
            return false;
        }

        return blocks.find(pos) != blocks.end();
    }

    void RemoveBlock(glm::ivec3 pos) {
        if (blocks.find(pos) != blocks.end()) {
            blocks.erase(pos);
            dirty = true;
        }
    }

    void Draw(unsigned int shader, unsigned int texture, glm::mat4 view, glm::mat4 projection) {
        if (blocks.empty()) return;
        if (!vao || !vbo || !ibo) {
            std::cerr << "Error: Buffer objects are not properly initialized" << std::endl;
            return;
        }

        if (dirty && !meshGenerationQueued && !meshGenerationInProgress) {
            meshGenerationQueued = true;
            return;
        }

        if (vertices.empty() || indices.empty()) {
            return;
        }

        // Draw the chunk
        glUseProgram(shader);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);

        glUniformMatrix4fv(glGetUniformLocation(shader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

        glUniform1i(glGetUniformLocation(shader, "texture1"), 0);

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(position * CHUNK_SIZE));
        glUniformMatrix4fv(glGetUniformLocation(shader, "model"), 1, GL_FALSE, glm::value_ptr(model));

        vao->Bind();
        ibo->Bind();

        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);

        ibo->Unbind();
        vao->Unbind();
    }

    void GreedyMesh(){
        auto getIndex = [](int x, int y, int z, int f) {
            return ((x * CHUNK_SIZE + y) * CHUNK_SIZE + z) * 6 + f;
        };
        std::vector<bool> processed(CHUNK_SIZE*CHUNK_SIZE*CHUNK_SIZE*6, false);
        
        for(int dir = 0; dir < 6; dir++){
            int axis;

            if(dir < 2) axis = 2;
            else if(dir < 4) axis = 1;
            else axis = 0;

            for(int d = 0; d < CHUNK_SIZE; d++){
                for(int v = 0; v < CHUNK_SIZE; v++){
                    for(int u = 0; u < CHUNK_SIZE; u++){
                        glm::ivec3 pos;
                        
                        if(axis ==0) pos = glm::ivec3(d, u ,v);
                        else if(axis == 1) pos = glm::ivec3(u,d,v);
                        else pos = glm::ivec3(u,v,d);

                        if(processed[getIndex(pos.x, pos.y, pos.z, dir)]) {
                            continue;
                        }

                        if(!HasBlock(pos)) continue;

                        glm::ivec3 neighborPos = pos + neighborOffsets[dir];
                        bool shouldRender = false;

                        if(!HasBlock(neighborPos) || IsTransparent(neighborPos) && !IsTransparent(pos)) shouldRender = true;

                        if(!shouldRender){
                            processed[getIndex(pos.x, pos.y, pos.z, dir)] = true;
                            continue;
                        }

                        glm::ivec2 rectSize = FindMaxRectSize(pos, dir, processed);

                        AddFaceToMesh(pos, rectSize, dir);
                    }
                }
            }
        }
    }
    
    glm::ivec2 FindMaxRectSize(const glm::ivec3& startPos, int faceDir,
        std::vector<bool>& processed) {

        auto getIndex = [](int x, int y, int z, int f) {
            return ((x * CHUNK_SIZE + y) * CHUNK_SIZE + z) * 6 + f;
        };

        int u, v, w;
        if (faceDir == 0 || faceDir == 1) { // Front/Back faces (Z axis)
            u = 0; v = 1; w = 2; // X, Y, Z
        }
        else if (faceDir == 2 || faceDir == 3) { // Top/Bottom faces (Y axis)
            u = 0; v = 2; w = 1; // X, Z, Y
        }
        else { // Right/Left faces (X axis)
            u = 2; v = 1; w = 0; // Y, Z, X
        }

        BlockType startBlockType = blocks[startPos].block_type;

        int maxWidth = 0;
        while (true) {
            glm::ivec3 checkPos = startPos;
            checkPos[u] = startPos[u] + maxWidth;

            if (checkPos[u] >= CHUNK_SIZE) break;

            if (!HasBlock(checkPos)) break;

            if (blocks[checkPos].block_type != startBlockType) break;

            glm::ivec3 neighborPos = checkPos + neighborOffsets[faceDir];
            if (HasBlock(neighborPos)) {
                if (!(IsTransparent(neighborPos) && !IsTransparent(checkPos))) {
                    break;
                }
            }

            if (processed[getIndex(checkPos.x, checkPos.y, checkPos.z, faceDir)]) break;

            maxWidth++;
        }

        int maxHeight = 0;
        bool canExtend = true;

        while (canExtend) {
            for (int i = 0; i < maxWidth; i++) {
                glm::ivec3 checkPos = startPos;
                checkPos[u] = startPos[u] + i;
                checkPos[v] = startPos[v] + maxHeight;

                if (checkPos[v] >= CHUNK_SIZE) {
                    canExtend = false;
                    break;
                }

                if (!HasBlock(checkPos)) {
                    canExtend = false;
                    break;
                }

                if (blocks[checkPos].block_type != startBlockType) {
                    canExtend = false;
                    break;
                }

                glm::ivec3 neighborPos = checkPos + neighborOffsets[faceDir];
                if (HasBlock(neighborPos)) {
                    if (!(IsTransparent(neighborPos) && !IsTransparent(checkPos))) {
                        canExtend = false;
                        break;
                    }
                }

                if (processed[getIndex(checkPos.x, checkPos.y, checkPos.z, faceDir)]) {
                    canExtend = false;
                    break;
                }
            }

            maxHeight++;
        }

        for (int dy = 0; dy < maxHeight; dy++) {
            for (int dx = 0; dx < maxWidth; dx++) {
                glm::ivec3 markPos = startPos;
                markPos[u] = startPos[u] + dx;
                markPos[v] = startPos[v] + dy;
                processed[getIndex(markPos.x, markPos.y, markPos.z, faceDir)] = true;
            }
        }

        return glm::ivec2(maxWidth, maxHeight);
    }

    bool IsTransparent(const glm::ivec3& pos) {
        if (!HasBlock(pos)) return true;

        BlockType type = blocks[pos].block_type;
        return type == LAVA; 
    }

    static std::string GetChunkFilename(const glm::ivec3& position) {
        return std::string("world/chunks/") + CHUNK_FILE_HEADER +
            std::to_string(position.x) + "_" +
            std::to_string(position.y) + "_" +
            std::to_string(position.z) +
            CHUNK_FILE_EXTENSION;
    }

    bool SaveToFile(const std::string& filename) const {
        auto start = std::chrono::high_resolution_clock::now();

        std::ofstream out(filename, std::ios::binary);
        if (!out) return false;

        out.write(CHUNK_FILE_HEADER, 4);
        uint8_t version = CHUNK_FILE_VERSION;
        out.write(reinterpret_cast<const char*>(&version), sizeof(version));

        out.write(reinterpret_cast<const char*>(&position), sizeof(position));

        uint32_t blockCount = static_cast<uint32_t>(blocks.size());
        out.write(reinterpret_cast<const char*>(&blockCount), sizeof(blockCount));

        for (const auto& [pos, block] : blocks) {
            out.write(reinterpret_cast<const char*>(&pos), sizeof(glm::ivec3));
            out.write(reinterpret_cast<const char*>(&block.block_type), sizeof(BlockType));
        }

        uint32_t vertCount = static_cast<uint32_t>(vertices.size());
        uint32_t idxCount = static_cast<uint32_t>(indices.size());
        out.write(reinterpret_cast<const char*>(&vertCount), sizeof(vertCount));
        out.write(reinterpret_cast<const char*>(&idxCount), sizeof(idxCount));

        if (vertCount > 0)
            out.write(reinterpret_cast<const char*>(vertices.data()), vertCount * sizeof(float));
        if (idxCount > 0)
            out.write(reinterpret_cast<const char*>(indices.data()), idxCount * sizeof(unsigned int));

        auto end = std::chrono::high_resolution_clock::now();
        std::cout << "SaveToFile: " << std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count() << " ms\n";
        std::cout << std::endl;

        return true;
    }

    bool LoadFromFile(const std::string& filename) {
        std::ifstream in(filename, std::ios::binary);
        if (!in) return false;

        // Read header
        char header[4];
        in.read(header, 4);
        if (std::string(header, 4) != std::string(CHUNK_FILE_HEADER)) return false;

        // Read version and check compression flag
        uint8_t versionByte = in.get();
        bool isCompressed = (versionByte & COMPRESSION_FLAG) != 0;
        uint8_t version = versionByte & ~COMPRESSION_FLAG; // Remove compression flag

        if (version != CHUNK_FILE_VERSION) return false;

        std::vector<char> buffer;

        if (isCompressed) {
            // Read original uncompressed size
            uint32_t originalSize;
            in.read(reinterpret_cast<char*>(&originalSize), sizeof(originalSize));

            // Read compressed size
            uint32_t compressedSize;
            in.read(reinterpret_cast<char*>(&compressedSize), sizeof(compressedSize));

            // Read compressed data
            std::vector<char> compressedBuffer(compressedSize);
            in.read(compressedBuffer.data(), compressedSize);

            // Allocate buffer of exact size needed
            buffer.resize(originalSize);

            // Decompress
            uLongf destLen = originalSize;
            int result = uncompress(reinterpret_cast<Bytef*>(buffer.data()), &destLen,
                reinterpret_cast<const Bytef*>(compressedBuffer.data()),
                compressedSize);

            if (result != Z_OK) {
                std::cerr << "Decompression failed with code: " << result
                    << " (buffer size: " << originalSize
                    << ", compressed size: " << compressedSize << ")" << std::endl;
                return false;
            }

            // Verify the decompressed size matches what we expected
            if (destLen != originalSize) {
                std::cerr << "Warning: Decompressed size (" << destLen
                    << ") doesn't match expected size (" << originalSize << ")" << std::endl;
                buffer.resize(destLen);
            }
        }
        else {
            // Read the rest of the file directly
            in.seekg(0, std::ios::end);
            std::streampos fileSize = in.tellg();
            in.seekg(5, std::ios::beg); // Skip header and version

            buffer.resize(fileSize - static_cast<std::streamoff>(5));
            in.read(buffer.data(), buffer.size());
        }

        // Parse the data
        const char* data = buffer.data();
        size_t offset = 0;

        // Helper to read from buffer
        auto readFromBuffer = [&data, &offset](void* dest, size_t size) {
            std::memcpy(dest, data + offset, size);
            offset += size;
            };

        // Read chunk position
        readFromBuffer(&position, sizeof(position));

        // Read blocks
        uint32_t blockCount;
        readFromBuffer(&blockCount, sizeof(blockCount));

        blocks.clear();
        for (uint32_t i = 0; i < blockCount; ++i) {
            glm::ivec3 pos;
            BlockType type;
            readFromBuffer(&pos, sizeof(glm::ivec3));
            readFromBuffer(&type, sizeof(BlockType));
            blocks[pos] = Block(pos, type);
        }

        // Read mesh data counts
        uint32_t vertCount, idxCount;
        readFromBuffer(&vertCount, sizeof(vertCount));
        readFromBuffer(&idxCount, sizeof(idxCount));

        // Read mesh data
        vertices.resize(vertCount);
        if (vertCount > 0)
            readFromBuffer(vertices.data(), vertCount * sizeof(float));

        indices.resize(idxCount);
        if (idxCount > 0)
            readFromBuffer(indices.data(), idxCount * sizeof(unsigned int));

        vertexCount = vertCount / 8;
        indexCount = idxCount;
        dirty = false;
        meshReady = true;
        UpdateBuffers();

        return true;
    }
};

#endif