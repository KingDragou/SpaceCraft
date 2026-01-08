#pragma once
#define STB_PERLIN_IMPLEMENTATION
#include "Chunk.h"
#include <stb/stb_perlin.h>
#include <random>
#include <cmath>
#include <glm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/gtx/hash.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_map>
#include <queue>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <atomic>
#include <shared_mutex>
#include <vector>
#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "Camera.h"
#include <zlib.h>
#include "Textures.h"
#include <unordered_set>
#include <unordered_map>

struct ChunkGenerator {
private:
    std::mt19937 rng;
    float noiseScale = 0.1f;

public:
    enum AsteroidType {
        ROCKY,          
        METALLIC,      
        ICY,         
        CARBONACEOUS, 
        SILICON_RICH, 
        IRON_RICH,   
        GOLD_RICH, 
        CRYSTALLINE,   
        VOLCANIC,     
        URANIUM_RICH,
        count
    };
    ChunkGenerator() : rng(std::random_device{}()) {}

    void GenerateRandomAsteroidType(Chunk& chunk){
        std::uniform_int_distribution<int> choice(1, 8);
        int random = choice(rng);

        switch (random) {
        case 1:
        {
            std::uniform_int_distribution<int> a_choice(6, 13);
            std::uniform_int_distribution<int> b_choice(1, static_cast<int>(BlockType::count) - 1);
            GenerateAsteroid(chunk, chunk.position, a_choice(rng), static_cast<BlockType>(b_choice(rng)));
            break;
        }
        case 2:
        {
            GenerateLargeAsteroid(chunk);
            break;
        }

        case 3:
        {
            std::uniform_int_distribution<int> c_choice(5, 10);
            GenerateAnomalousAsteroid(chunk, chunk.position, c_choice(rng));
            break;
        }
        case 4:
        {
            std::uniform_int_distribution<int> d_choice(5, 10);
            std::uniform_int_distribution<int> e_choice(1, static_cast<int>(AsteroidType::count) - 1);
            GenerateTypedAsteroid(chunk, chunk.position, d_choice(rng), static_cast<AsteroidType>(e_choice(rng)));
            break;
        }
        case 5:
        {
            std::uniform_int_distribution<int> f_choice(3, 5);
            GenerateAsteroidField(chunk, f_choice(rng));
            break;
        }
        case 6:
        {
            std::uniform_int_distribution<int> g_choice(3, 5);
            GenerateLargeAsteroidField(chunk, g_choice(rng));
            break;
        }
        case 7:
        {
            std::uniform_int_distribution<int> h_choice(3, 5);
            GenerateSpecialAsteroidField(chunk, h_choice(rng));
            break;
        }
        }
    }

    void GenerateAsteroid(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType) {
        auto noiseFunction = [this](float x, float y, float z, float scale) {
            float noise1 = stb_perlin_noise3(x * scale, y * scale, z * scale, 0, 0, 0);
            float noise2 = stb_perlin_noise3(x * scale * 2.0f, y * scale * 2.0f, z * scale * 2.0f, 0, 0, 0) * 0.5f;
            float noise3 = stb_perlin_noise3(x * scale * 4.0f, y * scale * 4.0f, z * scale * 4.0f, 0, 0, 0) * 0.25f;
            float noise4 = stb_perlin_noise3(x * scale * 8.0f, y * scale * 8.0f, z * scale * 8.0f, 0, 0, 0) * 0.125f;

            return noise1 + noise2 + noise3 + noise4;
            };

        std::uniform_real_distribution<float> elongationDist(0.6f, 1.8f);
        std::uniform_real_distribution<float> flatteningDist(0.6f, 1.4f);
        std::uniform_real_distribution<float> noiseMagnitudeDist(0.3f, 0.7f);
        std::uniform_real_distribution<float> rotationDist(0.0f, 3.14159f);

        float elongationX = elongationDist(rng);
        float elongationY = elongationDist(rng);
        float elongationZ = elongationDist(rng);
        float noiseMagnitude = noiseMagnitudeDist(rng);

        float rotX = rotationDist(rng);
        float rotY = rotationDist(rng);
        float rotZ = rotationDist(rng);

        glm::mat4 rotationMatrix = glm::mat4(1.0f);
        rotationMatrix = glm::rotate(rotationMatrix, rotX, glm::vec3(1, 0, 0));
        rotationMatrix = glm::rotate(rotationMatrix, rotY, glm::vec3(0, 1, 0));
        rotationMatrix = glm::rotate(rotationMatrix, rotZ, glm::vec3(0, 0, 1));

        for (int x = -radius - 5; x <= radius + 5; x++) {
            for (int y = -radius - 5; y <= radius + 5; y++) {
                for (int z = -radius - 5; z <= radius + 5; z++) {
                    glm::vec3 rotatedPos = rotationMatrix * glm::vec4(x, y, z, 1.0f);

                    glm::vec3 deformedPos = glm::vec3(
                        rotatedPos.x / elongationX,
                        rotatedPos.y / elongationY,
                        rotatedPos.z / elongationZ
                    );

                    float distance = glm::length(deformedPos);

                    if (distance <= radius) {
                        float noise = noiseFunction(
                            (center.x + x) * 0.1f,
                            (center.y + y) * 0.1f,
                            (center.z + z) * 0.1f,
                            noiseScale);

                        float largeNoise = stb_perlin_noise3(
                            (center.x + x) * 0.05f,
                            (center.y + y) * 0.05f,
                            (center.z + z) * 0.05f,
                            0, 0, 0);

                        float deformation = noise * noiseMagnitude + largeNoise * 0.8f;

                        float shellThickness = radius * 0.3f;
                        float coreRadius = radius - shellThickness;

                        // Determine if this block should be placed
                        bool placeBlock = false;

                        if (distance < coreRadius) {
                            // Solid core with some noise-based cavities
                            placeBlock = (noise > -0.8f);

                            // Add some large-scale internal structures
                            if (largeNoise > 0.7f && rng() % 5 == 0) {
                                placeBlock = false; // Create large internal voids
                            }
                        }
                        else {
                            // Outer shell with more variation
                            float normalizedDist = (distance - coreRadius) / shellThickness;
                            float threshold = -0.2f + normalizedDist * 0.8f; // Gradually increase threshold

                            // Add more dramatic surface features
                            threshold += largeNoise * 0.3f;

                            placeBlock = (noise > threshold);
                        }

                        // Add the block to the chunk if it should be placed
                        if (placeBlock) {
                            glm::ivec3 blockPos(center.x + x, center.y + y, center.z + z);

                            // Make sure the position is within chunk bounds
                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE/2 &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE/2 &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE/2) {
                                chunk.AddBlock(blockPos, blockType);
                            }
                        }
                    }
                }
            }
        }

        // Add surface details like craters and ridges
        AddCraters(chunk, center, radius, blockType);
        AddSurfaceRidges(chunk, center, radius, blockType);

        AddResourceVeins(chunk, center, radius, METAL, 0.3f);
        AddResourceVeins(chunk, center, radius, IRON_ORE, 0.35f);
        AddResourceVeins(chunk, center, radius, SILICON, 0.3f);
        AddResourceVeins(chunk, center, radius, CARBON, 0.25f);

        AddResourceVeins(chunk, center, radius, GOLD_ORE, 0.1f);
    }
    void GenerateLargeAsteroid(Chunk& chunk) {
        glm::ivec3 center(CHUNK_SIZE / 2, CHUNK_SIZE / 2, CHUNK_SIZE / 2);
        int radius = CHUNK_SIZE  /3;

        // Create a complex noise function for asteroid shape
        auto noiseFunction = [this](float x, float y, float z, float scale) {
            // Combine multiple noise frequencies for more detail
            float noise1 = stb_perlin_noise3(x * scale, y * scale, z * scale, 0, 0, 0);
            float noise2 = stb_perlin_noise3(x * scale * 2.0f, y * scale * 2.0f, z * scale * 2.0f, 0, 0, 0) * 0.5f;
            float noise3 = stb_perlin_noise3(x * scale * 4.0f, y * scale * 4.0f, z * scale * 4.0f, 0, 0, 0) * 0.25f;
            float noise4 = stb_perlin_noise3(x * scale * 8.0f, y * scale * 8.0f, z * scale * 8.0f, 0, 0, 0) * 0.125f;

            return noise1 + noise2 + noise3 + noise4;
            };

        // Generate random shape parameters
        std::uniform_real_distribution<float> elongationDist(0.6f, 1.8f);
        std::uniform_real_distribution<float> flatteningDist(0.5f, 1.4f);
        std::uniform_real_distribution<float> noiseMagnitudeDist(0.2f, 0.7f);
        std::uniform_real_distribution<float> rotationDist(0.0f, 3.14159f);

        // Random shape deformation parameters
        float elongationX = elongationDist(rng);
        float elongationY = elongationDist(rng);
        float elongationZ = elongationDist(rng);
        float noiseMagnitude = noiseMagnitudeDist(rng);

        // Random rotation angles
        float rotX = rotationDist(rng);
        float rotY = rotationDist(rng);
        float rotZ = rotationDist(rng);

        // Create rotation matrices
        glm::mat4 rotationMatrix = glm::mat4(1.0f);
        rotationMatrix = glm::rotate(rotationMatrix, rotX, glm::vec3(1, 0, 0));
        rotationMatrix = glm::rotate(rotationMatrix, rotY, glm::vec3(0, 1, 0));
        rotationMatrix = glm::rotate(rotationMatrix, rotZ, glm::vec3(0, 0, 1));

        // Create a sphere with noise-based deformation
        for (int x = -radius - 5; x <= radius + 5; x++) {
            for (int y = -radius - 5; y <= radius + 5; y++) {
                for (int z = -radius - 5; z <= radius + 5; z++) {
                    // Apply rotation to the position
                    glm::vec3 rotatedPos = rotationMatrix * glm::vec4(x, y, z, 1.0f);

                    // Apply elongation
                    glm::vec3 deformedPos = glm::vec3(
                        rotatedPos.x / elongationX,
                        rotatedPos.y / elongationY,
                        rotatedPos.z / elongationZ
                    );

                    // Calculate distance from center (ellipsoid distance)
                    float distance = glm::length(deformedPos);

                    // Base ellipsoid shape
                    if (distance <= radius) {
                        // Apply noise to create irregular surface
                        float noise = noiseFunction(
                            (center.x + x) * 0.1f,
                            (center.y + y) * 0.1f,
                            (center.z + z) * 0.1f,
                            noiseScale);

                        // Apply additional large-scale deformation
                        float largeNoise = stb_perlin_noise3(
                            (center.x + x) * 0.05f,
                            (center.y + y) * 0.05f,
                            (center.z + z) * 0.05f,
                            0, 0, 0);

                        // Combine different noise scales for more varied deformation
                        float deformation = noise * noiseMagnitude + largeNoise * 0.8f;

                        // Core is solid, outer shell has more variation
                        float shellThickness = radius * 0.3f;
                        float coreRadius = radius - shellThickness;

                        // Determine if this block should be placed
                        bool placeBlock = false;

                        if (distance < coreRadius) {
                            // Solid core with some noise-based cavities
                            placeBlock = (noise > -0.8f);

                            // Add some large-scale internal structures
                            if (largeNoise > 0.7f && rng() % 5 == 0) {
                                placeBlock = false; // Create large internal voids
                            }
                        }
                        else {
                            // Outer shell with more variation
                            float normalizedDist = (distance - coreRadius) / shellThickness;
                            float threshold = -0.2f + normalizedDist * 0.8f; // Gradually increase threshold

                            // Add more dramatic surface features
                            threshold += largeNoise * 0.3f;

                            placeBlock = (noise > threshold);
                        }

                        // Add the block to the chunk if it should be placed
                        if (placeBlock) {
                            glm::ivec3 blockPos(center.x + x, center.y + y, center.z + z);

                            // Make sure the position is within chunk bounds
                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                chunk.AddBlock(blockPos, STONE);
                            }
                        }
                    }
                }
            }
        }

        // Add surface details like craters and ridges
        AddCraters(chunk, center, radius, STONE);
        AddSurfaceRidges(chunk, center, radius, STONE);

        GenerateCaveSystem(chunk, center, radius);

        AddResourceVeins(chunk, center, radius, METAL, 0.4f);
        AddResourceVeins(chunk, center, radius, IRON_ORE, 0.35f);
        AddResourceVeins(chunk, center, radius, SILICON, 0.3f);
        AddResourceVeins(chunk, center, radius, CARBON, 0.25f);

        AddResourceVeins(chunk, center, radius, ICE, 0.2f);
        AddResourceVeins(chunk, center, radius, WATER_ICE, 0.15f);

        AddResourceVeins(chunk, center, radius, GOLD_ORE, 0.1f);
        AddResourceVeins(chunk, center, radius, URANIUM, 0.05f);
        AddResourceVeins(chunk, center, radius, CRYSTAL, 0.08f);

        std::uniform_int_distribution<int> featureDist(0, 100);
        int featureRoll = featureDist(rng);

        //decides what types of features to add near the core
        if (featureRoll < 30) {
            int coreRadius = radius / 3;
            glm::ivec3 coreOffset(
                (rng() % 5) - 2,
                (rng() % 5) - 2,
                (rng() % 5) - 2
            );
            AddCore(chunk, center + coreOffset, coreRadius, LAVA);

            AddResourceVeins(chunk, center + coreOffset, radius * 0.7f, LAVA, 0.15f);
        }
        else if (featureRoll < 50) {
            int coreRadius = radius / 4;
            glm::ivec3 coreOffset(
                (rng() % 5) - 2,
                (rng() % 5) - 2,
                (rng() % 5) - 2
            );
            AddCore(chunk, center + coreOffset, coreRadius, CRYSTAL);

            AddCrystalFormations(chunk, center + coreOffset, radius * 0.6f, 0.2f);
        }
        else if (featureRoll < 70) {
            int coreRadius = radius / 3;
            AddCore(chunk, center, coreRadius, METAL);

            AddResourceVeins(chunk, center, radius * 0.7f, METAL, 0.3f);
            AddResourceVeins(chunk, center, radius * 0.6f, IRON_ORE, 0.25f);
        }
        else if (featureRoll < 80) {
            int coreRadius = radius / 5;
            AddCore(chunk, center, coreRadius, GOLD_ORE);

            AddResourceVeins(chunk, center, radius * 0.5f, GOLD_ORE, 0.15f);
        }
        else if (featureRoll < 95) {
            int coreRadius = radius / 5;
            AddCore(chunk, center, coreRadius, URANIUM);

            AddResourceVeins(chunk, center, radius * 0.5f, URANIUM, 0.12f);
        }
        else {
            int coreRadius = radius / 3;
            AddCore(chunk, center, coreRadius, ICE);


            AddResourceVeins(chunk, center, radius * 0.7f, ICE, 0.25f);
            AddResourceVeins(chunk, center, radius * 0.6f, WATER_ICE, 0.2f);
        }
        if (rng() % 3 == 0) {
            int coreRadius = radius / 3;
            glm::ivec3 coreOffset(
                (rng() % 5) - 2,
                (rng() % 5) - 2,
                (rng() % 5) - 2
            );
            GenerateAsteroid(chunk, center + coreOffset, coreRadius, LAVA);
        }

        std::uniform_int_distribution<int> surfaceDist(0, 100);
        int surfaceRoll = surfaceDist(rng);

		//defcides what types of surface features to add
        if (surfaceRoll < 70) {
            AddCraters(chunk, center, radius, STONE, 0.8f);
        }
        if (surfaceRoll < 40 || surfaceRoll >= 70) {
            AddSurfaceRidges(chunk, center, radius, STONE, 0.7f);
        }
        if (surfaceRoll >= 85) {
            AddSurfaceSpikes(chunk, center, radius, CRYSTAL);
        }
        if (surfaceRoll < 80) {
            float regolithCoverage = 0.6f + (surfaceRoll / 100.0f) * 0.3f; // 60-90% coverage
            int regolithThickness = 1 + (surfaceRoll % 3); // 1-3 blocks thick
            AddSurfaceLayer(chunk, center, radius, REGOLITH, regolithCoverage, regolithThickness);
        }
        if (surfaceDist(rng) < 50) {
            float porosityLevel = 0.2f + (surfaceDist(rng) / 100.0f) * 0.3f; // 20-50% porosity
            AddPorosity(chunk, center, radius * 0.8f, porosityLevel);
        }
    }   
    void GenerateAnomalousAsteroid(Chunk& chunk, const glm::ivec3& center, int radius) {
        // Increase noise scale for more dramatic features
        float noiseScale = 0.3f;

        // Create a more complex noise function for interesting shapes
        auto noiseFunction = [this](float x, float y, float z, float scale) {
            // Combine multiple noise frequencies with different weights
            float noise1 = stb_perlin_noise3(x * scale, y * scale, z * scale, 0, 0, 0);
            float noise2 = stb_perlin_noise3(x * scale * 2.5f, y * scale * 2.5f, z * scale * 2.5f, 0, 0, 0) * 0.6f;
            float noise3 = stb_perlin_noise3(x * scale * 5.0f, y * scale * 5.0f, z * scale * 5.0f, 0, 0, 0) * 0.3f;
            float noise4 = stb_perlin_noise3(x * scale * 10.0f, y * scale * 10.0f, z * scale * 10.0f, 0, 0, 0) * 0.15f;

            return noise1 + noise2 + noise3 + noise4;
            };

        // Create a more extreme deformation function
        auto deformationFunction = [this](float x, float y, float z, float scale) {
            float deform = stb_perlin_noise3(x * scale * 0.3f, y * scale * 0.3f, z * scale * 0.3f, 0, 0, 0);
            return deform * 1.8f; // Increase deformation magnitude
            };

        // Generate the base asteroid shape with more extreme deformations
        for (int x = -radius; x <= radius; x++) {
            for (int y = -radius; y <= radius; y++) {
                for (int z = -radius; z <= radius; z++) {
                    glm::vec3 pos(x, y, z);

                    // Apply large-scale deformation to create asymmetry
                    float deform = deformationFunction(
                        center.x + x, center.y + y, center.z + z, 0.05f);

                    // Create elongated or squashed shape by applying different scaling
                    glm::vec3 deformedPos = glm::vec3(
                        x * (1.0f + deform * 0.3f),
                        y * (1.0f - deform * 0.2f),
                        z * (1.0f + deform * 0.5f)
                    );

                    // Calculate distance from center (ellipsoid distance)
                    float distance = glm::length(deformedPos);

                    // Apply noise to create irregular surface
                    float noise = noiseFunction(
                        (center.x + x) * 0.1f,
                        (center.y + y) * 0.1f,
                        (center.z + z) * 0.1f,
                        noiseScale);

                    // Apply additional large-scale deformation
                    float largeNoise = stb_perlin_noise3(
                        (center.x + x) * 0.05f,
                        (center.y + y) * 0.05f,
                        (center.z + z) * 0.05f,
                        0, 0, 0);

                    // Determine if we should place a block
                    bool placeBlock = false;
                    float adjustedRadius = radius * (1.0f + largeNoise * 0.7f);
                    float innerRadius = radius * 0.5f;

                    if (distance < adjustedRadius) {
                        // Create a hollow core with varying thickness
                        float shellThickness = radius * 0.5f;
                        
                        if (distance > innerRadius && distance < innerRadius + shellThickness) {
                            // Create a porous shell with varying density
                            float normalizedDist = (distance - innerRadius) / shellThickness;
                            float threshold = -0.2f + normalizedDist * 0.7f + noise * 0.3f;

                            placeBlock = (noise > threshold);
                        }
                        else if (distance <= innerRadius) {
                            // Create floating islands and structures inside the hollow core
                            float islandNoise = stb_perlin_noise3(
                                (center.x + x) * 0.15f,
                                (center.y + y) * 0.15f,
                                (center.z + z) * 0.15f,
                                0, 0, 0);

                            // Create more interesting internal structures
                            float detailNoise = stb_perlin_noise3(
                                (center.x + x) * 0.4f,
                                (center.y + y) * 0.4f,
                                (center.z + z) * 0.4f,
                                0, 0, 0);

                            // Create tendrils and floating structures
                            placeBlock = (islandNoise > 0.4f + detailNoise * 0.3f);
                        }
                    }

                    // Place the block if determined
                    if (placeBlock) {
                        glm::ivec3 blockPos(
                            center.x + x,
                            center.y + y,
                            center.z + z
                        );

                        // Ensure we're within chunk bounds
                        if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                            blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                            blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {

                            // Determine block type based on position and noise
                            BlockType blockType = STONE;

                            // Outer shell is mostly stone with some metal
                            if (distance > innerRadius) {
                                if (noise > 0.7f) {
                                    blockType = METAL;
                                }
                                else if (noise < -0.5f) {
                                    blockType = REGOLITH;
                                }
                            }
                            // Inner structures have more variety
                            else {
                                float typeNoise = stb_perlin_noise3(
                                    (center.x + x) * 0.2f,
                                    (center.y + y) * 0.2f,
                                    (center.z + z) * 0.2f,
                                    0, 0, 0);

                                if (typeNoise > 0.7f) {
                                    blockType = CRYSTAL;
                                }
                                else if (typeNoise > 0.4f) {
                                    blockType = METAL;
                                }
                                else if (typeNoise < -0.6f) {
                                    blockType = LAVA;
                                }
                            }

                            chunk.AddBlock(blockPos, blockType);
                        }
                    }
                }
            }
        }

        // Add crystal formations in the hollow core
        AddCrystalFormations(chunk, center, radius * 0.4f, 0.8f);

        // Add floating crystal spikes inside with more variety
        for (int i = 0; i < 12; i++) {
            std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
            std::uniform_real_distribution<float> distDist(0.2f, 0.4f);
            std::uniform_real_distribution<float> sizeDist(0.1f, 0.3f);

            float angle1 = angleDist(rng);
            float angle2 = angleDist(rng);
            float distance = distDist(rng) * radius;
            float spikeSize = sizeDist(rng) * radius;

            glm::vec3 spikePos(
                center.x + sin(angle1) * cos(angle2) * distance,
                center.y + sin(angle1) * sin(angle2) * distance,
                center.z + cos(angle1) * distance
            );

            // Alternate between crystal and lava spikes
            BlockType spikeType = (i % 3 == 0) ? LAVA : CRYSTAL;
            AddSurfaceSpikes(chunk, glm::ivec3(spikePos.x, spikePos.y, spikePos.z), spikeSize, spikeType);
        }

        // Add some resource veins for interest
        AddResourceVeins(chunk, center, radius * 0.8f, GOLD_ORE, 0.15f);
        AddResourceVeins(chunk, center, radius * 0.7f, URANIUM, 0.1f);

        // Create a few dramatic cracks or fissures
        for (int i = 0; i < 3; i++) {
            std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
            float angle = angleDist(rng);

            // Create a starting point on the surface
            glm::vec3 startPoint(
                center.x + sin(angle) * cos(angle) * radius * 0.9f,
                center.y + sin(angle) * sin(angle) * radius * 0.9f,
                center.z + cos(angle) * radius * 0.9f
            );

            // Direction toward center
            glm::vec3 direction = glm::normalize(glm::vec3(center) - startPoint);

            // Create a fissure by removing blocks in a jagged line
            float fissureLength = radius * 0.7f;
            float fissureWidth = radius * 0.15f;

            for (float t = 0; t < fissureLength; t += 0.5f) {
                glm::vec3 fissurePos = startPoint + direction * t;

                // Create a jagged pattern
                float jitter = stb_perlin_noise3(fissurePos.x * 0.5f, fissurePos.y * 0.5f, fissurePos.z * 0.5f, 0, 0, 0);

                // Remove blocks in a small radius around this point
                for (int dx = -fissureWidth; dx <= fissureWidth; dx++) {
                    for (int dy = -fissureWidth; dy <= fissureWidth; dy++) {
                        for (int dz = -fissureWidth; dz <= fissureWidth; dz++) {
                            glm::vec3 offset(dx + jitter * 2, dy + jitter * 2, dz + jitter * 2);
                            if (glm::length(offset) <= fissureWidth) {
                                glm::ivec3 removePos(
                                    fissurePos.x + dx,
                                    fissurePos.y + dy,
                                    fissurePos.z + dz
                                );

                                if (removePos.x >= 0 && removePos.x < CHUNK_SIZE &&
                                    removePos.y >= 0 && removePos.y < CHUNK_SIZE &&
                                    removePos.z >= 0 && removePos.z < CHUNK_SIZE) {
                                    chunk.RemoveBlock(removePos);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void GenerateTypedAsteroid(Chunk& chunk, const glm::ivec3& center, int radius, AsteroidType type) {
        switch (type) {
        case ROCKY:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddResourceVeins(chunk, center, radius, METAL, 0.2f);
            AddSurfaceLayer(chunk, center, radius, REGOLITH, 0.7f, 2);
			AddCraters(chunk, center, radius, STONE, 1.2f); //more craters
            break;
        case METALLIC:
            GenerateAsteroid(chunk, center, radius, METAL);
            AddResourceVeins(chunk, center, radius, STONE, 0.3f);
            AddResourceVeins(chunk, center, radius, IRON_ORE, 0.4f);
            AddCraters(chunk, center, radius, METAL, 0.5f); //less craters
            break;
        case ICY:
            GenerateAsteroid(chunk, center, radius, ICE);
            AddResourceVeins(chunk, center, radius, WATER_ICE, 0.5f);
            AddCore(chunk, center, radius * 0.5f, STONE);
            AddSurfaceRidges(chunk, center, radius, ICE, 0.5f); // Reduced ridge count
            break;
        case CARBONACEOUS:
            GenerateAsteroid(chunk, center, radius, CARBON);
            AddSurfaceLayer(chunk, center, radius, REGOLITH, 0.9f, 3);
            AddResourceVeins(chunk, center, radius, METAL, 0.2f);
            AddPorosity(chunk, center, radius, 0.4f);
            break;
        case SILICON_RICH:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddResourceVeins(chunk, center, radius, SILICON, 0.6f);
            AddCrystalFormations(chunk, center, radius, 0.3f);
            break;
        case IRON_RICH:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddResourceVeins(chunk, center, radius, IRON_ORE, 0.7f);
            AddCore(chunk, center, radius * 0.6f, METAL);
            AddSurfaceLayer(chunk, center, radius, REGOLITH, 0.8f, 2);
            break;
        case GOLD_RICH:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddResourceVeins(chunk, center, radius, GOLD_ORE, 0.5f);
            AddResourceVeins(chunk, center, radius, METAL, 0.3f);
            break;
        case CRYSTALLINE:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddCrystalFormations(chunk, center, radius, 0.7f);
            AddCore(chunk, center, radius * 0.4f, CRYSTAL);
            AddSurfaceSpikes(chunk, center, radius, CRYSTAL);
            break;
        case VOLCANIC:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddCore(chunk, center, radius * 0.5f, LAVA);
            AddResourceVeins(chunk, center, radius, LAVA, 0.4f);
            AddLavaFeatures(chunk, center, radius);
            break;
        case URANIUM_RICH:
            GenerateAsteroid(chunk, center, radius, STONE);
            AddResourceVeins(chunk, center, radius, URANIUM, 0.3f);
            AddCrystalFormations(chunk, center, radius, 0.2f);
            AddSurfaceLayer(chunk, center, radius, REGOLITH, 0.8f, 2);
            break;
        default:
            break;
        }
    }

    void GenerateSpecialAsteroidField(Chunk& chunk, int count) {
        GenerateAsteroidField(chunk, count - 1);

        std::uniform_int_distribution<int> posDist(CHUNK_SIZE / 4, 3 * CHUNK_SIZE / 4);
        std::uniform_int_distribution<int> sizeDist(6, 12);

        glm::ivec3 center(
            posDist(rng),
            posDist(rng),
            posDist(rng)
        );

        int radius = sizeDist(rng);

        GenerateAnomalousAsteroid(chunk, center, radius);
    }
    void GenerateAsteroidField(Chunk& chunk, int count) {
        std::uniform_int_distribution<int> posDist(5, CHUNK_SIZE - 5);
        std::uniform_int_distribution<int> sizeDist(3, 10);
        std::uniform_int_distribution<int> typeDist(0, 9); // 10 asteroid types

        for (int i = 0; i < count; i++) {
            glm::ivec3 center(
                posDist(rng),
                posDist(rng),
                posDist(rng)
            );

            int radius = sizeDist(rng);
            AsteroidType type = static_cast<AsteroidType>(typeDist(rng));

            GenerateTypedAsteroid(chunk, center, radius, type);
        }
    }    
    void GenerateLargeAsteroidField(Chunk& chunk, int count) {
        std::uniform_int_distribution<int> posDist(5,CHUNK_SIZE- 5);
        std::uniform_int_distribution<int> sizeDist(3, 10);
        std::uniform_int_distribution<int> typeDist(0, 9);

        for(int i = 0; i < count; i++) {
            glm::ivec3 center(
                posDist(rng),
                posDist(rng),
                posDist(rng)
            );

            int radius = sizeDist(rng);
            AsteroidType type = static_cast<AsteroidType>(typeDist(rng));

            GenerateLargeAsteroid(chunk);
		}
    }
    
    void AddCraters(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType) {
        std::uniform_int_distribution<int> craterCountDist(3, 7);
        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_real_distribution<float> depthDist(0.4f, 0.7f);
        std::uniform_int_distribution<int> sizeDist(2, radius / 2);

        int craterCount = craterCountDist(rng);

        for (int i = 0; i < craterCount; i++) {
            float theta = angleDist(rng);
            float phi = angleDist(rng);
            float r = radius * 0.9f; // Slightly inside the surface

            glm::vec3 craterPos(
                center.x + sin(theta) * cos(phi) * r,
                center.y + sin(theta) * sin(phi) * r,
                center.z + cos(theta) * r
            );

            int craterSize = sizeDist(rng);
            float craterDepth = depthDist(rng);

            for (int x = -craterSize; x <= craterSize; x++) {
                for (int y = -craterSize; y <= craterSize; y++) {
                    for (int z = -craterSize; z <= craterSize; z++) {
                        glm::vec3 offset(x, y, z);
                        float distFromCenter = glm::length(offset);

                        if (distFromCenter <= craterSize) {
                            float depth = craterDepth * (1.0f - (distFromCenter / craterSize) * (distFromCenter / craterSize));

                            glm::vec3 dirToCenter = glm::normalize(glm::vec3(center) - craterPos);

                            for (float d = 0; d < depth * craterSize; d += 0.5f) {
                                glm::ivec3 removePos(
                                    craterPos.x + x + dirToCenter.x * d,
                                    craterPos.y + y + dirToCenter.y * d,
                                    craterPos.z + z + dirToCenter.z * d
                                );

                                if (removePos.x >= 0 && removePos.x < CHUNK_SIZE &&
                                    removePos.y >= 0 && removePos.y < CHUNK_SIZE &&
                                    removePos.z >= 0 && removePos.z < CHUNK_SIZE) {
                                    chunk.RemoveBlock(removePos);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void AddSurfaceSpikes(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType) {
        std::uniform_int_distribution<int> spikeCount(5, 12);
        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_int_distribution<int> heightDist(3, 7);
        std::uniform_int_distribution<int> widthDist(1, 3);

        int spikes = spikeCount(rng);

        for (int i = 0; i < spikes; i++) {
            float theta = angleDist(rng);
            float phi = angleDist(rng);

            glm::vec3 spikeBase(
                center.x + sin(theta) * cos(phi) * radius,
                center.y + sin(theta) * sin(phi) * radius,
                center.z + cos(theta) * radius
            );

            glm::vec3 direction = glm::normalize(spikeBase - glm::vec3(center));

            int height = heightDist(rng);
            int width = widthDist(rng);

            for (int h = 0; h < height; h++) {
                // Width decreases as we go outward
                int currentWidth = std::max(1, width - h / 2);

                for (int dx = -currentWidth; dx <= currentWidth; dx++) {
                    for (int dy = -currentWidth; dy <= currentWidth; dy++) {
                        for (int dz = -currentWidth; dz <= currentWidth; dz++) {
                            if (dx * dx + dy * dy + dz * dz <= currentWidth * currentWidth) {
                                glm::vec3 offset(dx, dy, dz);

                                // Project offset to be perpendicular to spike direction
                                offset = offset - glm::dot(offset, direction) * direction;

                                glm::ivec3 blockPos(
                                    static_cast<int>(spikeBase.x + direction.x * h + offset.x),
                                    static_cast<int>(spikeBase.y + direction.y * h + offset.y),
                                    static_cast<int>(spikeBase.z + direction.z * h + offset.z)
                                );

                                if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                    blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                    blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                    chunk.AddBlock(blockPos, blockType);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void GenerateCaveSystem(Chunk& chunk, const glm::ivec3& center, int radius) {
        std::uniform_int_distribution<int> caveDist(2, 4);
        int caveCount = caveDist(rng);

        for (int c = 0; c < caveCount; c++) {
            std::uniform_real_distribution<float> startDist(0.2f, 0.6f);
            std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);

            float theta = angleDist(rng);
            float phi = angleDist(rng);
            float r = radius * startDist(rng);

            glm::vec3 caveStart(
                center.x + sin(theta) * cos(phi) * r,
                center.y + sin(theta) * sin(phi) * r,
                center.z + cos(theta) * r
            );

            // actual cave path
            std::uniform_int_distribution<int> segmentDist(5, 10);
            int segments = segmentDist(rng);

            glm::vec3 currentPos = caveStart;
            glm::vec3 direction(
                sin(angleDist(rng)) * cos(angleDist(rng)),
                sin(angleDist(rng)) * sin(angleDist(rng)),
                cos(angleDist(rng))
            );

            for (int s = 0; s < segments; s++) {
                // changing direction slightly for each segment
                direction = glm::normalize(direction + glm::vec3(
                    (rng() % 100) / 100.0f - 0.5f,
                    (rng() % 100) / 100.0f - 0.5f,
                    (rng() % 100) / 100.0f - 0.5f
                ) * 0.3f);

                // segment length
                std::uniform_int_distribution<int> lengthDist(4, 8);
                int length = lengthDist(rng);

                // radius may vary throughout the path
                std::uniform_real_distribution<float> radiusDist(1.5f, 3.0f);
                float caveRadius = radiusDist(rng);

                for (int i = 0; i < length; i++) {
                    glm::vec3 pos = currentPos + direction * static_cast<float>(i);

                    float localRadius = caveRadius * (1.0f + 0.2f * sin(i * 0.5f));

                    for (int x = -ceil(localRadius); x <= ceil(localRadius); x++) {
                        for (int y = -ceil(localRadius); y <= ceil(localRadius); y++) {
                            for (int z = -ceil(localRadius); z <= ceil(localRadius); z++) {
                                if (x * x + y * y + z * z <= localRadius * localRadius) {
                                    glm::ivec3 removePos(
                                        static_cast<int>(pos.x) + x,
                                        static_cast<int>(pos.y) + y,
                                        static_cast<int>(pos.z) + z
                                    );

                                    if (removePos.x >= 0 && removePos.x < CHUNK_SIZE &&
                                        removePos.y >= 0 && removePos.y < CHUNK_SIZE &&
                                        removePos.z >= 0 && removePos.z < CHUNK_SIZE) {
                                        chunk.RemoveBlock(removePos);
                                    }
                                }
                            }
                        }
                    }
                }

                currentPos = currentPos + direction * static_cast<float>(length);

                // in case it reaches too close to the edge, go back to the center
                glm::vec3 toCenter = glm::vec3(center) - currentPos;
                float distToCenter = glm::length(toCenter);
                if (distToCenter > radius * 0.8f) {                   
                    direction = glm::normalize(toCenter + direction * 0.5f);
                }
            }
        }
    }
    void AddCore(Chunk& chunk, const glm::ivec3& center, float radius, BlockType blockType) {
        for (int x = -radius; x <= radius; x++) {
            for (int y = -radius; y <= radius; y++) {
                for (int z = -radius; z <= radius; z++) {
                    float distance = glm::length(glm::vec3(x, y, z));

                    if (distance <= radius) {
                        float noise = stb_perlin_noise3(
                            (center.x + x) * 0.2f,
                            (center.y + y) * 0.2f,
                            (center.z + z) * 0.2f,
                            0, 0, 0);

                        if (distance + noise * 2.0f <= radius) {
                            glm::ivec3 blockPos(center.x + x, center.y + y, center.z + z);

                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                chunk.AddBlock(blockPos, blockType);
                            }
                        }
                    }
                }
            }
        }
    }
    void AddCrystalFormations(Chunk& chunk, const glm::ivec3& center, int radius, float density) {
        std::uniform_int_distribution<int> formationCount(3, 8);
        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_real_distribution<float> distDist(0.3f, 0.9f);
        std::uniform_int_distribution<int> sizeDist(2, 5);

        int formations = formationCount(rng);

        for (int i = 0; i < formations; i++) {
            float angle1 = angleDist(rng);
            float angle2 = angleDist(rng);
            float distance = distDist(rng) * radius;

            glm::vec3 formationCenter(
                center.x + sin(angle1) * cos(angle2) * distance,
                center.y + sin(angle1) * sin(angle2) * distance,
                center.z + cos(angle1) * distance
            );

            int size = sizeDist(rng);

            // actual crystal formation
            for (int x = -size; x <= size; x++) {
                for (int y = -size; y <= size; y++) {
                    for (int z = -size; z <= size; z++) {
                        float dist = glm::length(glm::vec3(x, y, z));

                        if (dist <= size) {
                            // crystals will be more sharp and jut out more
                            float noise = stb_perlin_noise3(
                                (formationCenter.x + x) * 0.5f,
                                (formationCenter.y + y) * 0.5f,
                                (formationCenter.z + z) * 0.5f,
                                0, 0, 0);

                            if (noise > 0.1f || dist < size * 0.5f) {
                                glm::ivec3 blockPos(
                                    static_cast<int>(formationCenter.x) + x,
                                    static_cast<int>(formationCenter.y) + y,
                                    static_cast<int>(formationCenter.z) + z
                                );

                                if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                    blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                    blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                    if (chunk.HasBlock(blockPos)) {
                                        chunk.AddBlock(blockPos, CRYSTAL);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void AddSurfaceLayer(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType, float coverage, int thickness) {
        for (int x = -radius - thickness; x <= radius + thickness; x++) {
            for (int y = -radius - thickness; y <= radius + thickness; y++) {
                for (int z = -radius - thickness; z <= radius + thickness; z++) {
                    float distance = glm::length(glm::vec3(x, y, z));

                    if (distance <= radius + thickness && distance >= radius - 1) {
                        float noise = stb_perlin_noise3(
                            (center.x + x) * 0.2f,
                            (center.y + y) * 0.2f,
                            (center.z + z) * 0.2f,
                            0, 0, 0);

                        // only place blocks with some probability based on frequency
                        if ((rng() % 100) / 100.0f < coverage && noise > -0.3f) {
                            glm::ivec3 blockPos(center.x + x, center.y + y, center.z + z);

                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                if (chunk.HasBlock(blockPos)) {
                                    chunk.AddBlock(blockPos, blockType);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void AddPorosity(Chunk& chunk, const glm::ivec3& center, int radius, float porosity) {
        for (int x = -radius; x <= radius; x++) {
            for (int y = -radius; y <= radius; y++) {
                for (int z = -radius; z <= radius; z++) {
                    float distance = glm::length(glm::vec3(x, y, z));

                    if (distance <= radius) {
                        // Create noise-based porosity
                        float noise = stb_perlin_noise3(
                            (center.x + x) * 0.2f,
                            (center.y + y) * 0.2f,
                            (center.z + z) * 0.2f,
                            0, 0, 0);

                        // Remove blocks based on noise and porosity
                        if (noise < porosity) {
                            glm::ivec3 blockPos(center.x + x, center.y + y, center.z + z);

                            // Make sure the position is within chunk bounds
                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                chunk.RemoveBlock(blockPos);
                            }
                        }
                    }
                }
            }
        }
    }
    void AddLavaFeatures(Chunk& chunk, const glm::ivec3& center, int radius) {
        std::uniform_int_distribution<int> featureCount(2, 5);
        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_int_distribution<int> sizeDist(3, 6);

        int features = featureCount(rng);

        for (int i = 0; i < features; i++) {
            // Random position on the asteroid surface
            float theta = angleDist(rng);
            float phi = angleDist(rng);

            glm::vec3 featureCenter(
                center.x + sin(theta) * cos(phi) * radius,
                center.y + sin(theta) * sin(phi) * radius,
                center.z + cos(theta) * radius
            );

            // Direction from center to surface
            glm::vec3 direction = glm::normalize(featureCenter - glm::vec3(center));

            // Size of this feature
            int size = sizeDist(rng);

            // Create a lava pool/flow
            for (int s = -size; s <= size; s++) {
                for (int t = -size; t <= size; t++) {
                    // Create a 2D disc on the surface
                    if (s * s + t * t <= size * size) {
                        // Create orthogonal vectors to direction
                        glm::vec3 tangent1, tangent2;

                        // Find a non-parallel vector to create tangent1
                        if (std::abs(direction.x) < 0.9f)
                            tangent1 = glm::cross(direction, glm::vec3(1, 0, 0));
                        else
                            tangent1 = glm::cross(direction, glm::vec3(0, 1, 0));

                        tangent1 = glm::normalize(tangent1);
                        tangent2 = glm::normalize(glm::cross(direction, tangent1));

                        // Position on the surface
                        glm::vec3 pos = featureCenter +
                            tangent1 * static_cast<float>(s) * 0.5f +
                            tangent2 * static_cast<float>(t) * 0.5f;

                        // Create a small depression filled with lava
                        for (int d = 0; d < 3; d++) {
                            glm::ivec3 blockPos(
                                static_cast<int>(pos.x) - direction.x * d,
                                static_cast<int>(pos.y) - direction.y * d,
                                static_cast<int>(pos.z) - direction.z * d
                            );

                            // Make sure the position is within chunk bounds
                            if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {
                                // Remove existing block to create depression
                                chunk.RemoveBlock(blockPos);

                                // Add lava block
                                if (d < 2) {
                                    chunk.AddBlock(blockPos, LAVA);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void AddCraters(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType, float density) {
        std::uniform_real_distribution<float> densityMult(0.5f, 1.5f);
        int baseCraterCount = 3 + static_cast<int>(radius / 2);
        int craterCount = static_cast<int>(baseCraterCount * density * densityMult(rng));

        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_real_distribution<float> depthDist(0.4f, 0.7f);
        std::uniform_int_distribution<int> sizeDist(2, radius / 2);

        for (int i = 0; i < craterCount; i++) {
            // Random position on the asteroid surface
            float theta = angleDist(rng);
            float phi = angleDist(rng);
            float r = radius * 0.9f; // Slightly inside the surface

            glm::vec3 craterPos(
                center.x + sin(theta) * cos(phi) * r,
                center.y + sin(theta) * sin(phi) * r,
                center.z + cos(theta) * r
            );

            // Crater properties
            int craterSize = sizeDist(rng);
            float craterDepth = depthDist(rng);

            // Create the crater by removing blocks
            for (int x = -craterSize; x <= craterSize; x++) {
                for (int y = -craterSize; y <= craterSize; y++) {
                    for (int z = -craterSize; z <= craterSize; z++) {
                        glm::vec3 offset(x, y, z);
                        float distFromCenter = glm::length(offset);

                        if (distFromCenter <= craterSize) {
                            // Crater shape function (parabolic)
                            float depth = craterDepth * (1.0f - (distFromCenter / craterSize) * (distFromCenter / craterSize));

                            // Direction from crater center to asteroid center
                            glm::vec3 dirToCenter = glm::normalize(glm::vec3(center) - craterPos);

                            // Remove blocks to form crater
                            for (float d = 0; d < depth * craterSize; d += 0.5f) {
                                glm::ivec3 removePos(
                                    craterPos.x + x + dirToCenter.x * d,
                                    craterPos.y + y + dirToCenter.y * d,
                                    craterPos.z + z + dirToCenter.z * d
                                );

                                // Make sure the position is within chunk bounds
                                if (removePos.x >= 0 && removePos.x <CHUNK_SIZE&&
                                    removePos.y >= 0 && removePos.y <CHUNK_SIZE&&
                                    removePos.z >= 0 && removePos.z < CHUNK_SIZE) {
                                    chunk.RemoveBlock(removePos);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    void AddSurfaceRidges(Chunk& chunk, const glm::ivec3& center, int radius, BlockType blockType, float density = 1.0f) {
        std::uniform_real_distribution<float> densityMult(0.5f, 1.5f);
        int baseRidgeCount = 2 + static_cast<int>(radius / 3);
        int ridgeCount = static_cast<int>(baseRidgeCount * density * densityMult(rng));

        std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
        std::uniform_int_distribution<int> heightDist(1, 3);
        std::uniform_int_distribution<int> widthDist(2, 5);
        std::uniform_int_distribution<int> lengthDist(radius / 2, radius);

        for (int i = 0; i < ridgeCount; i++) {
            // Random starting position on the asteroid surface
            float theta = angleDist(rng);
            float phi = angleDist(rng);

            glm::vec3 ridgeStart(
                center.x + sin(theta) * cos(phi) * radius,
                center.y + sin(theta) * sin(phi) * radius,
                center.z + cos(theta) * radius
            );

            // Direction from center to surface point (normalized)
            glm::vec3 normalDir = glm::normalize(ridgeStart - glm::vec3(center));

            // Create a random direction along the surface
            glm::vec3 tangent1, tangent2;

            // Find a non-parallel vector to create tangent1
            if (std::abs(normalDir.x) < 0.9f)
                tangent1 = glm::cross(normalDir, glm::vec3(1, 0, 0));
            else
                tangent1 = glm::cross(normalDir, glm::vec3(0, 1, 0));

            tangent1 = glm::normalize(tangent1);
            tangent2 = glm::normalize(glm::cross(normalDir, tangent1));

            // Random direction along the surface
            float ridgeAngle = angleDist(rng);
            glm::vec3 ridgeDir = glm::normalize(
                tangent1 * cos(ridgeAngle) +
                tangent2 * sin(ridgeAngle)
            );

            // Ridge dimensions
            int ridgeHeight = heightDist(rng);
            int ridgeWidth = widthDist(rng);
            int ridgeLength = lengthDist(rng);

            // Create a winding ridge path
            glm::vec3 currentPos = ridgeStart;

            for (int l = 0; l < ridgeLength; l++) {
                // Slightly change direction for a winding path
                ridgeDir = glm::normalize(ridgeDir + glm::vec3(
                    (rng() % 100) / 100.0f - 0.5f,
                    (rng() % 100) / 100.0f - 0.5f,
                    (rng() % 100) / 100.0f - 0.5f
                ) * 0.2f);

                // Project ridgeDir to be tangent to the surface
                ridgeDir = ridgeDir - glm::dot(ridgeDir, normalDir) * normalDir;
                ridgeDir = glm::normalize(ridgeDir);

                // Update normal direction based on current position
                normalDir = glm::normalize(currentPos - glm::vec3(center));

                // Create a cross-section of the ridge
                for (int w = -ridgeWidth; w <= ridgeWidth; w++) {
                    for (int h = 0; h < ridgeHeight; h++) {
                        // Cross-section shape (higher in the middle)
                        float heightFactor = 1.0f - (static_cast<float>(std::abs(w)) / ridgeWidth) * 0.7f;
                        int localHeight = static_cast<int>(ridgeHeight * heightFactor);

                        if (h <= localHeight) {
                            // Calculate position
                            glm::vec3 crossDir = glm::normalize(glm::cross(ridgeDir, normalDir));

                            glm::vec3 pos = currentPos +
                                crossDir * static_cast<float>(w) * 0.5f +
                                normalDir * static_cast<float>(h) * 0.5f;

                            glm::ivec3 blockPos(
                                static_cast<int>(pos.x),
                                static_cast<int>(pos.y),
                                static_cast<int>(pos.z)
                            );

                            // Make sure the position is within chunk bounds
                            if (blockPos.x >= 0 && blockPos.x <CHUNK_SIZE&&
                                blockPos.y >= 0 && blockPos.y <CHUNK_SIZE&&
                                blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {

                                // Add noise to make the ridge more natural
                                float noise = stb_perlin_noise3(
                                    blockPos.x * 0.3f,
                                    blockPos.y * 0.3f,
                                    blockPos.z * 0.3f,
                                    0, 0, 0);

                                if (noise > -0.3f) {
                                    chunk.AddBlock(blockPos, blockType);
                                }
                            }
                        }
                    }
                }

                // Move along the ridge
                currentPos = currentPos + ridgeDir * 0.8f;

                // Check if we're still on the asteroid
                float distFromCenter = glm::length(currentPos - glm::vec3(center));
                if (distFromCenter > radius * 1.1f || distFromCenter < radius * 0.8f) {
                    break; // Stop if we go too far from the surface
                }
            }
        }
    }
    void AddResourceVeins(Chunk& chunk, const glm::ivec3& center, int radius, BlockType resourceType, float density) {
        // Create a few veins
        std::uniform_int_distribution<int> veinCount(2, 5);
        int veins = veinCount(rng);

        for (int v = 0; v < veins; v++) {
            // Random starting point within the asteroid
            std::uniform_real_distribution<float> angleDist(0, 2 * 3.14159f);
            std::uniform_real_distribution<float> distDist(0.3f, 0.8f);

            float angle1 = angleDist(rng);
            float angle2 = angleDist(rng);
            float distance = distDist(rng) * radius;

            glm::vec3 veinStart(
                center.x + sin(angle1) * cos(angle2) * distance,
                center.y + sin(angle1) * sin(angle2) * distance,
                center.z + cos(angle1) * distance
            );

            // Create a vein in a random direction
            glm::vec3 direction(
                sin(angleDist(rng)) * cos(angleDist(rng)),
                sin(angleDist(rng)) * sin(angleDist(rng)),
                cos(angleDist(rng))
            );

            // Length of the vein
            std::uniform_int_distribution<int> lengthDist(3, radius);
            int length = lengthDist(rng);

            // Create the vein
            for (int i = 0; i < length; i++) {
                glm::vec3 pos = veinStart + direction * static_cast<float>(i);

                // Add some randomness to the vein
                float noise = stb_perlin_noise3(
                    pos.x * noiseScale * 2,
                    pos.y * noiseScale * 2,
                    pos.z * noiseScale * 2,
                    0, 0, 0);

                // Create a small cluster at this point
                int clusterSize = 2 + (noise > 0.5f ? 1 : 0);

                for (int dx = -clusterSize; dx <= clusterSize; dx++) {
                    for (int dy = -clusterSize; dy <= clusterSize; dy++) {
                        for (int dz = -clusterSize; dz <= clusterSize; dz++) {
                            if (dx * dx + dy * dy + dz * dz <= clusterSize * clusterSize) {
                                glm::ivec3 blockPos(
                                    static_cast<int>(pos.x) + dx,
                                    static_cast<int>(pos.y) + dy,
                                    static_cast<int>(pos.z) + dz
                                );

                                // Check if within chunk and within asteroid
                                if (blockPos.x >= 0 && blockPos.x < CHUNK_SIZE &&
                                    blockPos.y >= 0 && blockPos.y < CHUNK_SIZE &&
                                    blockPos.z >= 0 && blockPos.z < CHUNK_SIZE) {

                                    float distFromCenter = glm::length(glm::vec3(
                                        blockPos.x - center.x,
                                        blockPos.y - center.y,
                                        blockPos.z - center.z
                                    ));

                                    // Only place if within asteroid and if there's already a block there
                                    if (distFromCenter <= radius && chunk.HasBlock(blockPos)) {
                                        // Replace with resource with some probability
                                        if ((rng() % 100) / 100.0f < density) {
                                            chunk.AddBlock(blockPos, resourceType);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
};

struct ChunkPositionHash {
    size_t operator()(const glm::ivec3& pos) const {
        return std::hash<int>()(pos.x) ^
            (std::hash<int>()(pos.y) << 1) ^
            (std::hash<int>()(pos.z) << 2);
    }
};

class Frustum {
private:
    std::array<glm::vec4, 6> planes;

public:
    void Update(const glm::mat4& view, const glm::mat4& proj) {
        glm::mat4 vp = proj * view;

        // Extract frustum planes from view-projection matrix
        // Left plane
        planes[0].x = vp[0][3] + vp[0][0];
        planes[0].y = vp[1][3] + vp[1][0];
        planes[0].z = vp[2][3] + vp[2][0];
        planes[0].w = vp[3][3] + vp[3][0];

        // Right plane
        planes[1].x = vp[0][3] - vp[0][0];
        planes[1].y = vp[1][3] - vp[1][0];
        planes[1].z = vp[2][3] - vp[2][0];
        planes[1].w = vp[3][3] - vp[3][0];

        // Bottom plane
        planes[2].x = vp[0][3] + vp[0][1];
        planes[2].y = vp[1][3] + vp[1][1];
        planes[2].z = vp[2][3] + vp[2][1];
        planes[2].w = vp[3][3] + vp[3][1];

        // Top plane
        planes[3].x = vp[0][3] - vp[0][1];
        planes[3].y = vp[1][3] - vp[1][1];
        planes[3].z = vp[2][3] - vp[2][1];
        planes[3].w = vp[3][3] - vp[3][1];

        // Near plane
        planes[4].x = vp[0][3] + vp[0][2];
        planes[4].y = vp[1][3] + vp[1][2];
        planes[4].z = vp[2][3] + vp[2][2];
        planes[4].w = vp[3][3] + vp[3][2];

        // Far plane
        planes[5].x = vp[0][3] - vp[0][2];
        planes[5].y = vp[1][3] - vp[1][2];
        planes[5].z = vp[2][3] - vp[2][2];
        planes[5].w = vp[3][3] - vp[3][2];

        // Normalize planes
        for (auto& plane : planes) {
            float len = sqrt(plane.x * plane.x + plane.y * plane.y + plane.z * plane.z);
            plane /= len;
        }
    }

    bool IsChunkVisible(const glm::ivec3& chunk_pos, int chunk_size) {
        // Convert chunk position to world space
        glm::vec3 center = glm::vec3(chunk_pos * chunk_size) + glm::vec3(chunk_size / 2);
        float radius = chunk_size * 0.87f; // Approximate bounding sphere

        // Test against all frustum planes
        for (const auto& plane : planes) {
            float dist = plane.x * center.x + plane.y * center.y + plane.z * center.z + plane.w;
            if (dist < -radius) {
                return false; // Outside frustum
            }
        }

        return true; // Inside or intersecting frustum
    }
};


class ChunkManager {
private:
    std::unordered_map<glm::ivec3, std::shared_ptr<Chunk>, ChunkPositionHash> current_chunks;
    std::vector<std::shared_ptr<Chunk>> chunks_to_render;
    std::vector<std::shared_ptr<Chunk>> chunks_to_remove;
    std::atomic<bool> running{ true };

    unsigned int max_chunk_queue_length = 10;
    std::vector<std::thread> threads;
    std::queue<std::shared_ptr<Chunk>> chunk_queue;
    Camera& camera;
    Frustum frustum;
    ChunkGenerator generator;

    std::mutex chunkQueueMutex;
    std::queue<std::pair<glm::ivec3, std::shared_ptr<Chunk>>> readyChunks;

    std::mutex meshQueueMutex;
    std::queue<std::shared_ptr<Chunk>> meshGenerationQueue;
    std::condition_variable meshQueueCondition;

    std::mutex saveQueueMutex;
    std::queue<std::shared_ptr<Chunk>> saveQueue;
    std::condition_variable saveQueueCondition;
    std::atomic<bool> savingInProgress{ false };

    void save_worker_func() {
        while (running) {
            std::shared_ptr<Chunk> chunk = nullptr;

            {
                std::unique_lock<std::mutex> lock(saveQueueMutex);
                saveQueueCondition.wait(lock, [this] {
                    return !saveQueue.empty() || !running;
                    });

                if (!running) break;

                chunk = saveQueue.front();
                saveQueue.pop();
            }

            if (chunk) {
                std::string filename = Chunk::GetChunkFilename(chunk->position);

                // Create directories if they don't exist
                std::filesystem::path filepath(filename);
                std::filesystem::create_directories(filepath.parent_path());

                // Save the chunk
                if (!chunk->SaveToFile(filename)) {
                    std::cerr << "Failed to save chunk at " <<
                        chunk->position.x << "," <<
                        chunk->position.y << "," <<
                        chunk->position.z << std::endl;
                }
                else {
                    std::cout << "Saved chunk at " <<
                        chunk->position.x << "," <<
                        chunk->position.y << "," <<
                        chunk->position.z << std::endl;
                }
            }
        }
    }

    void mesh_worker_func() {
        while (running) {
            std::shared_ptr<Chunk> chunk = nullptr;

            {
                std::unique_lock<std::mutex> lock(meshQueueMutex);
                meshQueueCondition.wait(lock, [this] {
                    return !meshGenerationQueue.empty() || !running;
                    });

                if (!running) break;

                chunk = meshGenerationQueue.front();
                meshGenerationQueue.pop();
            }

            if (chunk) {
                chunk->meshGenerationInProgress = true;
                chunk->GenerateMesh();

                // Only update buffers if we have data
                if (chunk->vertices.size() > 0 && chunk->indices.size() > 0) {
                    std::lock_guard<std::mutex> lock(chunk->meshMutex);

                    // Set the vertex and index counts before updating buffers
                    chunk->vertexCount = chunk->vertices.size() / 8; // 8 floats per vertex
                    chunk->indexCount = chunk->indices.size();

                    chunk->UpdateBuffers();
                }

                chunk->meshGenerationInProgress = false;
                chunk->meshReady = true;
                chunk->meshGenerationQueued = false;
            }
        }
    }

    void worker_func() {
        while (running) {
            glm::ivec3 pos;
            {
                std::unique_lock<std::mutex> lock(chunkQueueMutex);
                if (chunk_queue.empty()) continue;
                pos = chunk_queue.front()->position;
                chunk_queue.pop();
            }
            auto chunk = std::make_shared<Chunk>(pos);
            generator.GenerateRandomAsteroidType(*chunk);
            {
                std::unique_lock<std::mutex> lock(chunkQueueMutex);
                readyChunks.emplace(pos, std::move(chunk));
            }
        }
    }

    inline void start_workers(){
        unsigned int threadCount = std::thread::hardware_concurrency();
        unsigned int chunkGenWorkers = threadCount / 4;
        unsigned int meshGenWorkers = threadCount / 2;
        unsigned int saveWorkers = threadCount / 4;

        chunkGenWorkers = std::max(1u, chunkGenWorkers);
        meshGenWorkers = std::max(1u, meshGenWorkers);
        saveWorkers = std::max(1u, saveWorkers);

        std::cout << "Starting " << chunkGenWorkers << " chunk generation threads, "
            << meshGenWorkers << " mesh generation threads, and "
            << saveWorkers << " save threads" << std::endl;

        for (unsigned int i = 0; i < chunkGenWorkers; i++) {
            threads.push_back(std::thread(&ChunkManager::worker_func, this));
        }

        for (unsigned int i = 0; i < meshGenWorkers; i++) {
            threads.push_back(std::thread(&ChunkManager::mesh_worker_func, this));
        }

        for (unsigned int i = 0; i < saveWorkers; i++) {
            threads.push_back(std::thread(&ChunkManager::save_worker_func, this));
        }
    }

    inline void end_workers(){
        meshQueueCondition.notify_all();
        saveQueueCondition.notify_all();

        for (auto& thread : threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }

        std::cout << "ChunkManager shutdown complete" << std::endl;
    }

public:
    ChunkManager(Camera& camera) : camera(camera) {
        running = true;
        start_workers();
    }

    ~ChunkManager() {
        running = false;
        end_workers();
    }

    void QueueChunkForSaving(std::shared_ptr<Chunk> chunk) {
        std::unique_lock<std::mutex> lock(saveQueueMutex);
        saveQueue.push(chunk);
        saveQueueCondition.notify_one();
    }

    void SaveAllChunks() {
        savingInProgress = true;
        std::cout << "Starting to save all chunks..." << std::endl;

        for (const auto& pair : current_chunks) {
            QueueChunkForSaving(pair.second);
        }

        while (true) {
            std::unique_lock<std::mutex> lock(saveQueueMutex);
            if (saveQueue.empty()) {
                break;
            }
            lock.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        std::cout << "All chunks saved successfully." << std::endl;
        savingInProgress = false;
    }

    void QueueChunkForMeshGeneration(std::shared_ptr<Chunk> chunk) {
        if (!chunk->meshGenerationQueued && !chunk->meshGenerationInProgress) {
            std::unique_lock<std::mutex> lock(meshQueueMutex);
            meshGenerationQueue.push(chunk);
            chunk->meshGenerationQueued = true;
            meshQueueCondition.notify_one();
        }
    }

    void AddChunk(std::shared_ptr<Chunk> chunk) {
        current_chunks[chunk->position] = chunk;
    }

    void Update(glm::mat4& proj) {
        frustum.Update(camera.GetViewMatrix(), proj);

        chunks_to_render.clear();
        for (const auto& pair : current_chunks) {
            if (frustum.IsChunkVisible(pair.first, CHUNK_SIZE)) {
                chunks_to_render.push_back(pair.second);

                if (pair.second->dirty && !pair.second->meshGenerationQueued && !pair.second->meshGenerationInProgress) {
                    QueueChunkForMeshGeneration(pair.second);
                }
            }
        }
    }

    void RenderChunks(unsigned int shader, unsigned int texture, glm::mat4 view, glm::mat4 projection) {
        for (auto& chunk : chunks_to_render) {
            chunk->Draw(shader, texture, view, projection);
        }
    }

    glm::ivec3 getPlayerChunkPos(){
        return glm::ivec3(camera.Position) / CHUNK_SIZE;
    }
};