#define GLM_ENABLE_EXPERIMENTAL
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <fstream>
#include <iostream>
#include <string>
#include <sstream>
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Buffers.h"
#include "ChunkHandling.h"
#include "Shaders.h"
#include "Textures.h"
#include "Camera.h"
#include "Block.h"
#include "Chunk.h"
#include <ctime>
#include <map>
#include <chrono>
#include <cstdlib>
#include <filesystem>

static bool wire_on = false;
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void processInput(GLFWwindow* window);
Camera camera(glm::vec3(0.0f, 0.0f, 3.0f));

static Texture texture;

float lastX = 800.0f;
float lastY = 800.0f;
bool firstMouse = true;
float deltaTime = 0.0f;
float lastFrame = 0.0f;
int frameCount = 0;
float lastFPSTime = 0.0f;
float fps = 0.0f;
float updateTime = 0.0f;
float renderTime = 0.0f;
float totalTime = 0.0f;
bool showChunkBoundaries = false;
std::mt19937 rng;

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* primaryMonitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(primaryMonitor);

    GLFWwindow* window = glfwCreateWindow(mode->width, mode->height, "SpaceCraft", NULL, NULL);

    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    
    if(!gladLoadGL()) { std::cerr<<"GLAD init failed\n"; return -1;}

    unsigned int defaultVAO;
    glGenVertexArrays(1, &defaultVAO);
    glBindVertexArray(defaultVAO);

    glfwSwapInterval(1);

    glfwSetCursorPosCallback(window, mouse_callback);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glFrontFace(GL_CW);
    glViewport(0, 0, mode->width, mode->height);

    camera.Position = glm::vec3(0.0f, 0.0f, 3.0f);
    camera.Front = glm::normalize(glm::vec3(0.0f, 0.0f, -1.0f));
    camera.Up = glm::vec3(0.0f, 1.0f, 0.0f);
    camera.updateCameraVectors();
    Texture tex;
    tex.load("../assets/smiley.png");

    shader_src src = parseShader("../assets/Cube.shader");
    unsigned int shader = CreateShader(src.vert_src, src.frag_src);
    ChunkGenerator generator;
    //std::vector<std::shared_ptr<Chunk>> chunks;
    //ChunkManager chunk_manager(camera);

    glm::ivec3 chunkPos = glm::ivec3(0,0,0);

    std::shared_ptr<Chunk> chunk = std::make_shared<Chunk>(chunkPos);
    generator.GenerateLargeAsteroid(*chunk);

    /*if (!chunk->LoadFromFile(chunk->GtChunkFilename(chunkPos))) {
        glm::ivec3 center(CHUNK_SIZE / 6, CHUNK_SIZE / 6, CHUNK_SIZE / 6);
        generator.GenerateLargeAsteroid(*chunk);
    }

    chunk_manager.AddChunk(chunk);*/

    if (chunk->dirty) {
        chunk->GenerateMesh();
        chunk->UpdateBuffers();
    }

    //chunks.push_back(chunk);

    glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1280.0f / 960.0f, 0.1f, 750.0f);
  
    unsigned int modelLocation = glGetUniformLocation(shader, "model");

    glUseProgram(shader);

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
		
        processInput(window);

		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        chunk->Draw(shader, tex.getID(), camera.GetViewMatrix(), projection);
        
        //chunk_manager.Update(projection);

        //chunk_manager.RenderChunks(shader, tex.getID(), camera.GetViewMatrix(), projection);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    //chunk_manager.SaveAllChunks();

    glDeleteProgram(shader);

    glfwTerminate();

    return 0;
}

void processInput(GLFWwindow* window){
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }

    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
        if (wire_on) {
            wire_on = false;
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        }
    }

    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
        if (!wire_on) {
            wire_on = true;
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }
    }

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        camera.ProcessKeyboard(FORWARD, deltaTime);
    }

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    }

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        camera.ProcessKeyboard(LEFT, deltaTime);
    }

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        camera.ProcessKeyboard(RIGHT, deltaTime);
    }


    float currentTime = glfwGetTime();
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn){

    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}