#include <thread>
#include <chrono>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <shader.h>
#include <gameloop.h>
#include <vertices.h>
#include <indices.h>
#include <shaderdata.h>

#define GLM_FORCE_SSE2
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"


MouseData gMouse = {0, 0};

void main_game(GLFWwindow* window) {

    //cube

    const float quadVertices[] = {
        -1.0f,  1.0f, 0.0f,
        -1.0f, -1.0f, 0.0f,
        1.0f, -1.0f, 0.0f,

        -1.0f,  1.0f, 0.0f,
        1.0f, -1.0f, 0.0f,
        1.0f,  1.0f, 0.0f
    };

    GLuint quadVAO = 0, quadVBO = 0;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);

    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    glBindVertexArray(0);

    //indencis

    Shader shader;
    shader.loadShaderProgramFromFile("../../assets/vertex.glsl", "../../assets/frag.glsl");
    shader.bind();

    GLint uView = shader.getUniformLocation("uView");
    GLint uFov = shader.getUniformLocation("uFov");
    GLint uPos = shader.getUniformLocation("uPos");
    GLint uRot = shader.getUniformLocation("uRot");
    GLint iTime = shader.getUniformLocation("uTime");
    GLint iRes = shader.getUniformLocation("uRes");

    GLint uSunDir = shader.getUniformLocation("uSunDir");
    GLint uSunStrength = shader.getUniformLocation("uSunStrength");
    GLint uShadowBlur = shader.getUniformLocation("uShadowBlur");

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    ImGui::StyleColorsDark();

    glm::vec3 pos = glm::vec3(0, 1, 0);
    glm::vec2 rot = glm::vec2(0);
    float fov = 90.0f;

    float moveSpeed = 2.0f;
    float sensitivity = 20.0f;

    bool mouse_enabled = true;
    bool tab_pressed = false;

    double prevX = 0.0f, prevY = 0.0f;

    float targetFPS = 240.0;
    double targetFrameTime = 1.0 / targetFPS;
    double lastTime = glfwGetTime();

    glm::vec3 sun_dir = glm::vec3(0.6, 0.5, -0.5);
    float sun_strength = 1.0f;
    float shadow_blur = 16.0f;

    while (!glfwWindowShouldClose(window)) {
        double targetFrameTime = 1.0 / targetFPS;

        double currentTime = glfwGetTime();
        float dt = static_cast<float>(currentTime - lastTime);
        lastTime = currentTime;

        int fbWidth = 0, fbHeight = 0;
        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);

        glViewport(0, 0, fbWidth, fbHeight);

        glClearColor(0.4,0.4,0.4,0.4);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (glfwGetKey(window, GLFW_KEY_GRAVE_ACCENT) == GLFW_PRESS) { 
            if(!tab_pressed) {
                mouse_enabled = !mouse_enabled;
                if (!mouse_enabled) {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                } else {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                }
            }
            tab_pressed = true;
        } else { tab_pressed = false; }

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            return;
        }

        // Input | Rotation

        if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) { fov -= 40.0f * dt; }
        if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS) { fov += 40.0f * dt; }
        fov = glm::clamp(fov, 0.001f, 179.999f);

        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)  { rot.x += sensitivity * 5 * dt; }
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { rot.x -= sensitivity * 5 * dt; }

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)   { rot.y += sensitivity * 5 * dt; }
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) { rot.y -= sensitivity * 5 * dt; }

        // Rotation clamping
        if (mouse_enabled) {
            double delX = gMouse.x - prevX;
            double delY = gMouse.y - prevY;

            rot.x += delX * sensitivity * dt;
            rot.y -= delY * sensitivity * dt;

            prevX = gMouse.x; prevY = gMouse.y;
        }
            
        rot.x = std::fmod(rot.x, 360.0f);
        if (rot.x < 0.0f) { rot.x += 360.0f; }
        rot.y = glm::clamp(rot.y, -89.9f, 89.9f);

        float aspect = (float)fbWidth / (float)fbHeight;
        glm::mat4 Projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);

        float yawRad   = glm::radians(rot.x);
        float pitchRad = glm::radians(rot.y);

        glm::vec3 forward{
            std::cos(pitchRad) * std::sin(yawRad),
            std::sin(pitchRad),
            std::cos(pitchRad) * std::cos(yawRad)
        };

        glm::mat4 view = glm::lookAt(pos, pos + forward, glm::vec3(0.0f, 1.0f, 0.0f));


        //movement
        glm::vec3 worldUp{0.0f, 1.0f, 0.0f};
        glm::vec3 flatForward{std::sin(yawRad), 0.0f, std::cos(yawRad)};
        glm::vec3 flatRight{std::cos(yawRad), 0.0f, -std::sin(yawRad)};

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) { pos += flatForward * moveSpeed * dt; }
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) { pos -= flatForward * moveSpeed * dt; }
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) { pos += flatRight   * moveSpeed * dt; }
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) { pos -= flatRight   * moveSpeed * dt; }
        //if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) { pos.y += moveSpeed * dt; }
        //if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) { pos.y -= moveSpeed * dt; }

        float t = shadow_blur / 32.0f;
        float k = 256.0f * powf(4.0f / 256.0f, t);
        float strength = 1.0f - t * t;

        shader.bind();

        if (uView != -1) { glUniformMatrix4fv(uView, 1, GL_FALSE, glm::value_ptr(view)); }
        if (uFov != -1) { glUniform1f(uFov, glm::radians(fov)); }
        if (uPos != -1) { glUniform3f(uPos, pos.x, pos.y, pos.z); }
        if (uRot != -1) { glUniform2f(uRot, glm::radians(rot.x), glm::radians(rot.y)); }
        if (iTime != -1) { glUniform1f(iTime, (float)currentTime); }
        if (iRes != -1) { glUniform2f(iRes, (float)fbWidth, (float)fbHeight); }

        if (uSunDir != -1) { glUniform3f(uSunDir, sun_dir.x, sun_dir.y, sun_dir.z); }
        if (uSunStrength != -1) { glUniform1f(uSunStrength, sun_strength); }
        if (uShadowBlur != -1) { glUniform1f(uShadowBlur, k); }

        GLuint queries[2];
        glGenQueries(2, queries);
        int qi = 0;
        double gpuMs = 0.0;
        bool first = true;

        glBeginQuery(GL_TIME_ELAPSED, queries[qi]);
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glEndQuery(GL_TIME_ELAPSED);

        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        if (!first) {
            GLuint64 ns = 0;
            glGetQueryObjectui64v(queries[1 - qi], GL_QUERY_RESULT, &ns);
            gpuMs = ns / 1.0e6;
        }
        first = false;
        qi = 1 - qi;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("meowlicious debug panel", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Text("FPS: %.2f", ImGui::GetIO().Framerate);
        ImGui::Text("GPU: %.3f ms", gpuMs);
        ImGui::Text("FOV: %.2f", fov);
        ImGui::Text("Camera position: %.2f, %.2f, %.2f", pos.x, pos.y, pos.z);
        ImGui::Text("Camera rotation: %.2f, %.2f", rot.x, rot.y);
        ImGui::SliderFloat("Target framerate", &targetFPS, 1.0f, 860.0f, "%.0f");
        ImGui::SliderFloat("Move speed",  &moveSpeed,   0.0f, 100.0f);
        ImGui::SliderFloat("Sensitivity", &sensitivity, 0.0f, 100.0f);

        if (ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Sun strength", &sun_strength, 0.0f, 5.0f);
            ImGui::DragFloat3("Sun direction", glm::value_ptr(sun_dir), 0.01f);
            ImGui::SliderFloat("Shadow blur", &shadow_blur, 0.0f, 32.0f);
        }
        ImGui::End();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();

        double frameEndTime = lastTime + targetFrameTime;
        double timeRemaining = frameEndTime - glfwGetTime();

        if (timeRemaining > 0.002) {
            std::this_thread::sleep_for(std::chrono::duration<double>(timeRemaining - 0.002));
        }
        while (glfwGetTime() < frameEndTime) {}
    }
}
