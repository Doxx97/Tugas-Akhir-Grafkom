#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm/glm.hpp>
#include <glm/glm/gtc/matrix_transform.hpp>
#include <glm/glm/gtc/type_ptr.hpp>

#include <shader_m.h>
#include <camera.h>
#include <model.h>

#include <imgui.h>
#include <imgui/backends/imgui_impl_glfw.h>
#include <imgui/backends/imgui_impl_opengl3.h>

#include <vector>
#include <cmath>
#include <string>
#include <map>
#include <iostream>

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

Camera camera(glm::vec3(0.0f, 0.0f, 20.0f));

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;

bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

bool mousePressed = false;
bool simulationPaused = false;
bool pKeyPressed = false;

std::string selectedPlanet = "";
std::string hoveredPlanet = "";
glm::vec3 selectedPlanetPosition;


struct Planet {
    Model* model;
    std::string name;
    float orbitRadius;
    float orbitSpeed;
    float scale;
    glm::vec3 currentPosition;
};

float crosshairVertices[] = {
     0.0f,  0.02f,
     0.02f, 0.0f,
     0.0f, -0.02f,
    -0.02f, 0.0f
};

unsigned int loadCubemap(std::vector<std::string> faces)
{
    unsigned int textureID;

    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;

    for (unsigned int i = 0; i < faces.size(); i++)
    {
        unsigned char *data = stbi_load(
            faces[i].c_str(),
            &width,
            &height,
            &nrChannels,
            0
        );

        if (data)
        {
            glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
                0,
                GL_RGB,
                width,
                height,
                0,
                GL_RGB,
                GL_UNSIGNED_BYTE,
                data
            );

            stbi_image_free(data);
        }
        else
        {
            std::cout << "Cubemap failed: "
                      << faces[i]
                      << std::endl;

            stbi_image_free(data);
        }
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR);

    glTexParameteri(GL_TEXTURE_CUBE_MAP,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR);

    glTexParameteri(GL_TEXTURE_CUBE_MAP,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE);

    glTexParameteri(GL_TEXTURE_CUBE_MAP,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE);

    glTexParameteri(GL_TEXTURE_CUBE_MAP,
        GL_TEXTURE_WRAP_R,
        GL_CLAMP_TO_EDGE);

    return textureID;
}

std::vector<float> createOrbit(float radius)
{
    std::vector<float> vertices;

    const int segments = 100;

    for (int i = 0; i < segments; i++)
    {
        float angle = 2.0f * 3.1415926f * i / segments;

        float x = cos(angle) * radius;
        float z = sin(angle) * radius;

        vertices.push_back(x);
        vertices.push_back(0.0f);
        vertices.push_back(z);
    }

    return vertices;
}


float getPlanetScreenDistance(
    double mouseX,
    double mouseY,
    Planet& planet,
    glm::mat4 projection,
    glm::mat4 view)
{
    glm::vec4 viewport = glm::vec4(
        0,
        0,
        SCR_WIDTH,
        SCR_HEIGHT
    );

    glm::vec3 screenPos = glm::project(
        planet.currentPosition,
        view,
        projection,
        viewport
    );

    screenPos.y = SCR_HEIGHT - screenPos.y;

    float dx = mouseX - screenPos.x;
    float dy = mouseY - screenPos.y;

    return sqrt(dx * dx + dy * dy);
}

std::map<std::string, std::string> planetDescriptions = {
    {
        "Mercury",
        "Planet closest to the Sun."
    },

    {
        "Venus",
        "Hottest planet in the Solar System."
    },

    {
        "Earth",
        "The only known planet supporting life."
    },

    {
        "Mars",
        "Known as the Red Planet."
    },

    {
        "Jupiter",
        "Largest planet in the Solar System."
    },

    {
        "Saturn",
        "Famous for its beautiful rings."
    },

    {
        "Uranus",
        "An ice giant with tilted rotation."
    },

    {
        "Neptune",
        "The farthest planet from the Sun."
    }
};

int main()
{
    glfwInit();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        SCR_WIDTH,
        SCR_HEIGHT,
        "Solar System",
        NULL,
        NULL
    );

    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;

        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    (void)io;

    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    stbi_set_flip_vertically_on_load(true);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
        glStencilOp(
            GL_KEEP,
            GL_KEEP,
            GL_REPLACE
        );
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

    Shader ourShader("src/planet.vs", "src/planet.fs");
    Shader skyboxShader("src/skybox.vs", "src/skybox.fs");
    Shader crosshairShader("src/crosshair.vs", "src/crosshair.fs");
    Shader outlineShader("src/outline.vs", "src/outline.fs");

    float skyboxVertices[] = {
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
         1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
         1.0f, -1.0f,  1.0f
    };

    unsigned int skyboxVAO, skyboxVBO;

    glGenVertexArrays(1, &skyboxVAO);
    glGenBuffers(1, &skyboxVBO);

    glBindVertexArray(skyboxVAO);

    glBindBuffer(GL_ARRAY_BUFFER, skyboxVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(skyboxVertices),
        skyboxVertices,
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        3 * sizeof(float),
        (void*)0
    );

    glEnableVertexAttribArray(0);

    unsigned int crosshairVAO, crosshairVBO;

    glGenVertexArrays(1, &crosshairVAO);
    glGenBuffers(1, &crosshairVBO);

    glBindVertexArray(crosshairVAO);

    glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(crosshairVertices),
        crosshairVertices,
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        2 * sizeof(float),
        (void*)0
    );

    glEnableVertexAttribArray(0);

    std::vector<std::string> faces
    {
        "src/skybox/bkg1_right.png",
        "src/skybox/bkg1_left.png",
        "src/skybox/bkg1_top.png",
        "src/skybox/bkg1_bot.png",
        "src/skybox/bkg1_front.png",
        "src/skybox/bkg1_back.png"
    };

    stbi_set_flip_vertically_on_load(false);

    unsigned int cubemapTexture = loadCubemap(faces);

    Model sunModel("src/objects/planet/sun/sun.obj");
    Model mercuryModel("src/objects/planet/mercury/mercury.obj");
    Model venusModel("src/objects/planet/venus/venus.obj");
    Model earthModel("src/objects/planet/earth/earth.obj");
    Model moonModel("src/objects/planet/moon/moon.obj");
    Model marsModel("src/objects/planet/mars/mars.obj");
    Model jupiterModel("src/objects/planet/jupiter/Jupiter.obj");
    Model saturnModel("src/objects/planet/saturn/Saturn.obj");
    Model uranusModel("src/objects/planet/uranus/uranus.obj");
    Model neptuneModel("src/objects/planet/neptune/neptune.obj");

    std::vector<Planet> planets = {
        { &mercuryModel, "Mercury", 3.0f, 1.5f, 0.15f },
        { &venusModel,   "Venus",   5.0f, 1.2f, 0.25f },
        { &earthModel,   "Earth",   7.0f, 1.0f, 0.30f },
        { &marsModel,    "Mars",    9.0f, 0.8f, 0.22f }, 
        { &jupiterModel, "Jupiter", 13.0f, 0.5f, 2.0f },
        { &saturnModel,  "Saturn",  17.0f, 0.4f, 1.2f },
        { &uranusModel,  "Uranus",  21.0f, 0.3f, 0.45f },
        { &neptuneModel, "Neptune", 25.0f, 0.2f, 0.45f }
    };

    std::vector<unsigned int> orbitVAOs;
    std::vector<unsigned int> orbitVBOs;

    for (Planet& planet : planets)
    {
        std::vector<float> orbitVertices = createOrbit(
            planet.orbitRadius
        );

    if (planet.name == "Sun")
    {
        planet.currentPosition =
            glm::vec3(-1.9f, 0.0f, 0.0f);

        continue;
    }

        unsigned int VAO, VBO;

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            orbitVertices.size() * sizeof(float),
            orbitVertices.data(),
            GL_STATIC_DRAW
        );

        glVertexAttribPointer(
            0,
            3,
            GL_FLOAT,
            GL_FALSE,
            3 * sizeof(float),
            (void*)0
        );

        glEnableVertexAttribArray(0);

        orbitVAOs.push_back(VAO);
        orbitVBOs.push_back(VBO);
    }

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = static_cast<float>(glfwGetTime());

        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);

        glClearColor(0.02f, 0.02f, 0.05f, 1.0f);
        glClear(
            GL_COLOR_BUFFER_BIT
            | GL_DEPTH_BUFFER_BIT
            | GL_STENCIL_BUFFER_BIT
        );

        glm::mat4 projection = glm::perspective(
            glm::radians(camera.Zoom),
            (float)SCR_WIDTH / (float)SCR_HEIGHT,
            0.1f,
            100.0f
        );

        glm::mat4 view = camera.GetViewMatrix();

        if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS)
        {
            if (!pKeyPressed)
            {
                pKeyPressed = true;
                simulationPaused = !simulationPaused;
            }
        }
        else
        {
            pKeyPressed = false;
        }

        ourShader.use();

        ourShader.setMat4("projection", projection);
        ourShader.setMat4("view", view);

        ourShader.setVec3("lightPos", glm::vec3(0.0f));
        ourShader.setVec3("viewPos", camera.Position);
        ourShader.setVec3("lightColor", glm::vec3(1.0f));

        for (int i = 0; i < orbitVAOs.size(); i++)
        {
            glm::mat4 orbitModel = glm::mat4(1.0f);

            ourShader.setMat4("model", orbitModel);

            glBindVertexArray(orbitVAOs[i]);

            glDrawArrays(GL_LINE_LOOP, 0, 100);
        }

        glm::mat4 sun = glm::mat4(1.0f);

        sun = glm::translate(
            sun,
            glm::vec3(-1.9f, 0.0f, 0.0f)
        );

        sun = glm::scale(sun, glm::vec3(1.5f));

        ourShader.setMat4("model", sun);

        ourShader.setBool("isSun", true);
        sunModel.Draw(ourShader);
        ourShader.setBool("isSun", false);

        static float pausedTime = 0.0f;

        float time;

        if(simulationPaused)
        {
            time = pausedTime;
        }
        else
        {
            time = glfwGetTime();
            pausedTime = time;
        }

        glm::vec3 earthPosition;
        // ===== UPDATE PLANET POSITIONS ===== //

for (Planet& planet : planets)
{
    float x = cos(time * planet.orbitSpeed)
        * planet.orbitRadius;

    float z = sin(time * planet.orbitSpeed)
        * planet.orbitRadius;

    planet.currentPosition =
        glm::vec3(x, 0.0f, z);
}

// ===== DETECT HOVER & CLICK ===== //

hoveredPlanet = "";

double centerX = SCR_WIDTH / 2.0;
double centerY = SCR_HEIGHT / 2.0;

float closestDistance = 999999.0f;

Planet* closestPlanet = nullptr;

for (Planet& planet : planets)
{
    float distance = getPlanetScreenDistance(
        centerX,
        centerY,
        planet,
        projection,
        view
    );

    float clickRadius =
    std::max(
        planet.scale * 180.0f,
        35.0f
    );

    if (distance < clickRadius
        && distance < closestDistance)
    {
        closestDistance = distance;
        closestPlanet = &planet;
    }
}

if (closestPlanet != nullptr)
{
    hoveredPlanet = closestPlanet->name;

    if (glfwGetMouseButton(
        window,
        GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        if (!mousePressed)
        {
            mousePressed = true;

            selectedPlanet =
                closestPlanet->name;

            selectedPlanetPosition =
                closestPlanet->currentPosition;

            simulationPaused = true;

            std::cout
                << "Selected: "
                << selectedPlanet
                << std::endl;
        }
    }
}

if (glfwGetMouseButton(
    window,
    GLFW_MOUSE_BUTTON_LEFT) == GLFW_RELEASE)
{
    mousePressed = false;
}


        for (int i = 0; i < planets.size(); i++)
        {
            Planet& planet = planets[i];

            float x = cos(time * planet.orbitSpeed)
                * planet.orbitRadius;

            float z = sin(time * planet.orbitSpeed)
                * planet.orbitRadius;

            glm::mat4 model = glm::mat4(1.0f);

            model = glm::translate(
                model,
                glm::vec3(x, 0.0f, z)
            );

            model = glm::rotate(
                model,
                time * 0.3f,
                glm::vec3(0.0f, 1.0f, 0.0f)
            );

            model = glm::scale(
                model,
                glm::vec3(planet.scale)
            );

            ourShader.setMat4("model", model);

            if (hoveredPlanet == planet.name)
            {
                glStencilFunc(GL_ALWAYS, 1, 0xFF);
                glStencilMask(0xFF);
            }
            else
            {
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            planet.model->Draw(ourShader);
            if (hoveredPlanet == planet.name)
            {
                glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
                glStencilMask(0x00);

                glDisable(GL_DEPTH_TEST);

                outlineShader.use();

                glm::mat4 outlineModel = model;

                outlineModel = glm::scale(
                    outlineModel,
                    glm::vec3(1.08f)
                );

                outlineShader.setMat4(
                    "projection",
                    projection
                );

                outlineShader.setMat4(
                    "view",
                    view
                );

                outlineShader.setMat4(
                    "model",
                    outlineModel
                );

                planet.model->Draw(outlineShader);

                glStencilMask(0xFF);

                glEnable(GL_DEPTH_TEST);

                ourShader.use();
                glStencilFunc(GL_ALWAYS, 0, 0xFF);
                glStencilMask(0xFF);
            }

            if(planet.name == "Earth")
            {
                earthPosition =
                    glm::vec3(x, 0.0f, z);
            }
        }

        


        float moonOrbitRadius = 1.0f;
        float moonOrbitSpeed = 3.0f;

        float moonX = earthPosition.x
            + cos(time * moonOrbitSpeed)
            * moonOrbitRadius;

        float moonZ = earthPosition.z
            + sin(time * moonOrbitSpeed)
            * moonOrbitRadius;

        glm::mat4 moon = glm::mat4(1.0f);

        moon = glm::translate(
            moon,
            glm::vec3(moonX, 0.0f, moonZ)
        );

        moon = glm::rotate(
            moon,
            time,
            glm::vec3(0.0f, 1.0f, 0.0f)
        );

        moon = glm::scale(
            moon,
            glm::vec3(0.1f)
        );

        ourShader.setMat4("model", moon);

        moonModel.Draw(ourShader);

        // ===== SUN HOVER =====

glm::vec3 sunScreenPos = glm::project(
    glm::vec3(-1.9f, 0.0f, 0.0f),
    view,
    projection,
    glm::vec4(0, 0, SCR_WIDTH, SCR_HEIGHT)
);

sunScreenPos.y = SCR_HEIGHT - sunScreenPos.y;

float sunDX = centerX - sunScreenPos.x;
float sunDY = centerY - sunScreenPos.y;

float sunDistance =
    sqrt(sunDX * sunDX + sunDY * sunDY);

if (sunDistance < 180.0f)
{
    closestDistance = sunDistance;

    hoveredPlanet = "Sun";

    if (glfwGetMouseButton(
        window,
        GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        if (!mousePressed)
        {
            mousePressed = true;

            selectedPlanet = "Sun";

            simulationPaused = true;
        }
    }
}

        for (Planet& planet : planets)
        {
            if (planet.name == "Moon")
            {
                planet.currentPosition =
                    glm::vec3(moonX, 0.0f, moonZ);
            }
        }

        glDepthFunc(GL_LEQUAL);

        skyboxShader.use();

        glm::mat4 skyboxView = glm::mat4(
            glm::mat3(camera.GetViewMatrix())
        );

        skyboxShader.setMat4("view", skyboxView);
        skyboxShader.setMat4("projection", projection);

        glBindVertexArray(skyboxVAO);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTexture);

        glDisable(GL_CULL_FACE);

        glDrawArrays(GL_TRIANGLES, 0, 36);

        glEnable(GL_CULL_FACE);

        glDepthFunc(GL_LESS);

        glDisable(GL_DEPTH_TEST);

        crosshairShader.use();

        glBindVertexArray(crosshairVAO);

        glDrawArrays(GL_LINE_LOOP, 0, 4);

        glEnable(GL_DEPTH_TEST);

        if(selectedPlanet != "")
        {
            std::string title =
                "Solar System | Selected Planet: "
                + selectedPlanet
                + " | Press P to Resume";

            glfwSetWindowTitle(window, title.c_str());
        }
        else
        {
            glfwSetWindowTitle(window, "Solar System");
        }

        // ===== IMGUI =====
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if(selectedPlanet != "")
        {
            ImGui::Begin("Planet Information");

            ImGui::Text("Planet: %s", selectedPlanet.c_str());

            ImGui::Separator();

            ImGui::TextWrapped(
                "%s",
                planetDescriptions[selectedPlanet].c_str()
            );

            ImGui::Spacing();

            if(ImGui::Button("Resume Simulation"))
            {
                simulationPaused = false;
                selectedPlanet = "";
            }

            ImGui::End();
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwTerminate();

    return 0;
}

void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}