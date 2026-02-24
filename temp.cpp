#include <iostream>
#include <string>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

const char* vertex_shader =
"#version 330 core\n"
"layout (location = 0) in vec2 aPos;\n"
"uniform vec2 uOffset;\n"
"uniform vec2 uScale;\n"
"void main()\n"
"{\n"
"    gl_Position = vec4(aPos * uScale + uOffset, 0.0, 1.0);\n"
"}\0";

const char* fragment_shader =
"#version 330 core\n"
"out vec4 FragColor;\n"
"uniform vec3 uColor;\n"
"void main()\n"
"{\n"
"    FragColor = vec4(uColor, 1.0);\n"
"}\0";

struct Obstacle {
    float x;
    float y;
    float w;
    float h;
    bool flying;
};

void window_resizing(GLFWwindow* window, int width, int height) {
    (void)window;
    glViewport(0, 0, width, height);
}

bool checkShaderCompilation(GLuint shader, const char* shaderName) {
    int success = 0;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cout << "ERROR::SHADER::" << shaderName << "::COMPILATION_FAILED\n"
                  << infoLog << std::endl;
        return false;
    }
    return true;
}

bool checkProgramLink(GLuint program) {
    int success = 0;
    char infoLog[512];
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(program, 512, NULL, infoLog);
        std::cout << "ERROR::PROGRAM::LINK_FAILED\n" << infoLog << std::endl;
        return false;
    }
    return true;
}

bool overlapAABB(float ax, float ay, float aw, float ah,
                 float bx, float by, float bw, float bh) {
    return (std::abs(ax - bx) * 2.0f < (aw + bw)) &&
           (std::abs(ay - by) * 2.0f < (ah + bh));
}

void drawRect(GLint uOffset, GLint uScale, GLint uColor,
              float x, float y, float w, float h,
              float r, float g, float b) {
    glUniform2f(uOffset, x, y);
    glUniform2f(uScale, w, h);
    glUniform3f(uColor, r, g, b);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    if (!glfwInit()) {
        std::cout << "cannot load GLFW library\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1000, 420, "Chrome Dino (OpenGL)", NULL, NULL);
    if (!window) {
        std::cout << "window openning is failed\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "glad functions cannot be loaded\n";
        glfwTerminate();
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, window_resizing);
    glViewport(0, 0, 1000, 420);

    float quadVertices[] = {
        -0.5f, -0.5f,
         0.5f, -0.5f,
         0.5f,  0.5f,
        -0.5f,  0.5f
    };

    GLuint VBO;
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    GLuint VAO;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertex_shader, NULL);
    glCompileShader(vs);
    if (!checkShaderCompilation(vs, "VERTEX")) {
        glDeleteShader(vs);
        glfwTerminate();
        return -1;
    }

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragment_shader, NULL);
    glCompileShader(fs);
    if (!checkShaderCompilation(fs, "FRAGMENT")) {
        glDeleteShader(vs);
        glDeleteShader(fs);
        glfwTerminate();
        return -1;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    if (!checkProgramLink(program)) {
        glDeleteShader(vs);
        glDeleteShader(fs);
        glDeleteProgram(program);
        glfwTerminate();
        return -1;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint uOffset = glGetUniformLocation(program, "uOffset");
    GLint uScale = glGetUniformLocation(program, "uScale");
    GLint uColor = glGetUniformLocation(program, "uColor");

    const float groundY = -0.72f;
    const float dinoX = -0.62f;
    const float dinoW = 0.10f;
    const float dinoHStand = 0.24f;
    const float dinoHDuck = 0.13f;

    float dinoH = dinoHStand;
    float dinoY = groundY + dinoH * 0.5f;
    float velY = 0.0f;
    const float gravity = -5.8f;
    const float jumpVel = 2.0f;

    float runSpeed = 1.15f;
    Obstacle obs;
    obs.x = 1.25f;
    obs.flying = false;
    obs.w = 0.08f;
    obs.h = 0.20f;
    obs.y = groundY + obs.h * 0.5f;

    auto respawnObstacle = [&]() {
        obs.x = 1.15f + static_cast<float>(std::rand() % 70) / 100.0f;
        obs.flying = (std::rand() % 100) < 35;
        if (obs.flying) {
            obs.w = 0.12f;
            obs.h = 0.10f;
            obs.y = groundY + 0.26f;
        } else {
            obs.w = 0.06f + static_cast<float>(std::rand() % 6) / 100.0f;
            obs.h = 0.17f + static_cast<float>(std::rand() % 12) / 100.0f;
            obs.y = groundY + obs.h * 0.5f;
        }
    };

    bool gameOver = false;
    bool onGround = true;
    bool jumpHeld = false;
    int score = 0;
    float scoreAcc = 0.0f;

    float cloudX = 0.6f;
    float cloudX2 = -0.1f;

    float lastTime = static_cast<float>(glfwGetTime());
    glfwSetWindowTitle(window, "Chrome Dino (OpenGL) | Score: 0");

    while (!glfwWindowShouldClose(window)) {
        float now = static_cast<float>(glfwGetTime());
        float dt = std::min(now - lastTime, 0.033f);
        lastTime = now;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, true);
        }

        if (!gameOver) {
            bool duck = glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS;
            bool jumpPressed = (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) ||
                               (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS);

            if (jumpPressed && !jumpHeld && onGround) {
                velY = jumpVel;
                onGround = false;
            }
            jumpHeld = jumpPressed;

            velY += gravity * dt;
            dinoY += velY * dt;

            dinoH = (duck && onGround) ? dinoHDuck : dinoHStand;
            float dinoBottom = dinoY - dinoH * 0.5f;
            if (dinoBottom <= groundY) {
                dinoY = groundY + dinoH * 0.5f;
                velY = 0.0f;
                onGround = true;
            }

            runSpeed = std::min(runSpeed + 0.06f * dt, 2.4f);
            obs.x -= runSpeed * dt;

            if (obs.x < -1.3f) {
                respawnObstacle();
            }

            if (overlapAABB(dinoX, dinoY, dinoW, dinoH, obs.x, obs.y, obs.w, obs.h)) {
                gameOver = true;
                std::string title = "Game Over | Score: " + std::to_string(score) + " | Press R";
                glfwSetWindowTitle(window, title.c_str());
            }

            scoreAcc += dt * 13.5f;
            int newScore = static_cast<int>(scoreAcc);
            if (newScore != score) {
                score = newScore;
                std::string title = "Chrome Dino (OpenGL) | Score: " + std::to_string(score);
                glfwSetWindowTitle(window, title.c_str());
            }

            cloudX -= 0.14f * dt;
            cloudX2 -= 0.09f * dt;
            if (cloudX < -1.3f) cloudX = 1.3f;
            if (cloudX2 < -1.3f) cloudX2 = 1.3f;
        } else {
            if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
                dinoH = dinoHStand;
                dinoY = groundY + dinoH * 0.5f;
                velY = 0.0f;
                onGround = true;
                jumpHeld = false;
                runSpeed = 1.15f;
                score = 0;
                scoreAcc = 0.0f;
                respawnObstacle();
                gameOver = false;
                glfwSetWindowTitle(window, "Chrome Dino (OpenGL) | Score: 0");
            }
        }

        glClearColor(0.98f, 0.98f, 0.98f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(program);
        glBindVertexArray(VAO);

        drawRect(uOffset, uScale, uColor, cloudX, 0.62f, 0.16f, 0.05f, 0.85f, 0.85f, 0.85f);
        drawRect(uOffset, uScale, uColor, cloudX2, 0.50f, 0.12f, 0.04f, 0.87f, 0.87f, 0.87f);

        drawRect(uOffset, uScale, uColor, 0.0f, groundY - 0.02f, 2.0f, 0.04f, 0.12f, 0.12f, 0.12f);

        for (int i = 0; i < 22; ++i) {
            float tx = -1.0f + i * 0.10f - std::fmod(now * runSpeed * 0.35f, 0.10f);
            drawRect(uOffset, uScale, uColor, tx, groundY - 0.055f, 0.03f, 0.012f, 0.34f, 0.34f, 0.34f);
        }

        drawRect(uOffset, uScale, uColor, dinoX, dinoY, dinoW, dinoH, 0.08f, 0.08f, 0.08f);

        drawRect(uOffset, uScale, uColor, obs.x, obs.y, obs.w, obs.h, 0.10f, 0.10f, 0.10f);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteProgram(program);
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glfwTerminate();
    return 0;
}
