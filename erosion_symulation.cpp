//learnOpenGL my beloved https://learnopengl.com/Lighting/Basic-Lighting
//post processing https://www.youtube.com/watch?v=RepvBIfpcwE

//do zrobienia
// z pre pass
// SSAO

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shaders.h"
#include "window.h"
#include "renderer.h"
#include "camera.h"
#include "world.h"
#include "player.h"
#include "errorReporting.h"
#include "framebuffer.h"
#include "simulation/simulation.h"

#include <iostream>

const float FOV = 70.0f;
const float TIMESTEP = 1.0f / 60.0f;

int main() {
    //glfw inicjalizacja
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, true);

    //base resolution on monitor settings
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    glfwWindowHint(GLFW_RED_BITS, mode->redBits);
    glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
    glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
    glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);
    const int SCR_WIDTH = mode->width, SCR_HEIGHT = mode->height;

    //tworzenie glfw window instance
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "erosion_symulation", monitor, NULL);
    if (window == NULL) {
        std::cout << "Stworzenie okna GLFW nieudane" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    //handle the window creation messages (show, focus, size) before loading
    glfwPollEvents();

    //camera
    camera& cam = camera::getCamera();

    //inicjalizacja glad PRZED urzyciem OpenGL
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Nieudana inicjalizacja GLAD" << std::endl;
        return -1;
    }

    //OPENGL------------------------------------------------------------------------
    glEnable(GL_CULL_FACE);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    enableReportGlErrors();

    //kompilacja shaderow
    shaders shaders;

    //frame buffer for post processing effects
    unsigned int mainShader = shaders.shaderProgramID();
    unsigned int basicPostShader = shaders.framebufferShaderProgramID();

    //set constants
    framebuffer framebuffer(SCR_WIDTH, SCR_HEIGHT);
    //initialize
    framebuffer.initialize();

    shaders.use(basicPostShader);
    shaders.setInt(basicPostShader, "screenTexture", 0);

    //vertices storage objects
    unsigned int SSBO, VAO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &SSBO);

    //Edging mode
    const bool WIREFRAME = false;

    //-----------------TRANSFORMATION MATRICES----------------------------//
    shaders.use(mainShader);
    //macierz modelu
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::rotate(model, glm::radians(-55.0f), glm::vec3(1.0f, 0.0f, 0.0f));

    //macierz widoku
    glm::mat4 view = glm::mat4(1.0f);
    view = glm::translate(view, glm::vec3(0.0f, 0.0f, -3.0f));

    //projekcja prespektywa
    float nearPlane = 0.3f;
    float farPlane = 2000.0f; //this should be automatically adjusted to render distance
    glm::mat4 projection = glm::mat4(1.0f);
    projection = glm::perspective(glm::radians(FOV), (float)SCR_WIDTH / (float)SCR_HEIGHT, nearPlane, farPlane);
    //projection = glm::ortho(0.0f, 60.0f, 0.0f, 10.0f, 0.1f, 1000.0f);

    //use shader wraper for this
    unsigned int modelLoc = glGetUniformLocation(mainShader, "model");
    unsigned int viewLoc = glGetUniformLocation(mainShader, "view");
    unsigned int nearLoc = glGetUniformLocation(mainShader, "near");
    unsigned int farLoc = glGetUniformLocation(mainShader, "far");

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, &view[0][0]);
    glUniform1f(nearLoc, nearPlane);
    glUniform1f(farLoc, farPlane);

    shaders.setMat4("projection", projection);
    //-------------------------------------------------------------------//

    //player
    player player(cam);

    //inicjalizacja swiata
    world world(player, cam);
    //std::thread chunkThread(chunkGenerationThread, std::ref(world));

    //inicjalizacja renderer
    renderer renderer(mainShader, world);

    //simulation separate thread
    simulationThread erosion;
    erosion.start();
    std::vector<double> erodedHeights;
    int erodedWidth = 0, erodedLength = 0;

    view = glm::lookAt(glm::vec3(0.0f, 0.0f, 3.0f), // [ rx ry rz 0 ]
                       glm::vec3(0.0f, 0.0f, 0.0f), // [ ux uy uz 0 ]
                       glm::vec3(0.0f, 1.0f, 0.0f));// [ dx dy dz 0 ]
                                                    // [ 0  0  0  1 ]

    //initial positon
    player.updatePlayerPositionVector(cam.getXYZ());
    world.updatePlayerPosition();

    //starting chunks are built before the loop (no window messages are handled while loading)
    world.createChunks();

    //capture the mouse only after loading, when the window handles messages again
    //(disabling it during loading can leave a frozen busy cursor on screen)
    glfwPollEvents();
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);

    //time (after loading so the first frame does not catch up the loading time)
    float timeAccumulator = 0.0f;
    float currentTime = (float)glfwGetTime();
    float newTime = (float)glfwGetTime();
    float frameTime = newTime - currentTime;

    //gravity move to velocity
    //const float GRAVITATIONAL_CONSTANT = 9.81f;

    //game loop
    while (!glfwWindowShouldClose(window)) {
        //time
        newTime = (float)glfwGetTime();
        frameTime = newTime - currentTime;
        currentTime = newTime;
        timeAccumulator += frameTime;

        //generate chunks around player
        world.createChunks();

        if (erosion.takeHeights(erodedHeights, erodedWidth, erodedLength)) {
            world.updateTerrain(erodedHeights, erodedWidth, erodedLength);
        }

        //bind framebuffer before drawing anything
        framebuffer.bindMainFramebuffer();

        //clear zbuffer
        glClearColor(0.2f, 0.62f, 0.9f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);

        //transformacje i time step
        while (timeAccumulator >= TIMESTEP) {
            //movement input
            processInput(window, TIMESTEP, player);

            /*
            //Gravity
            if (!world.onTheFloor) {
                fallingVelocity += GRAVITY * TIMESTEP;
                //cam.moveDown(fallingVelocity * TIMESTEP);
            }
            else if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
                fallingVelocity = JUMP_SPEED;
            }
            else {
                fallingVelocity = 0.0f;
            }*/

            //handle velocity, air resistance, friction and gravity
            player.movePlayer(TIMESTEP);
            world.updatePlayerPosition();

            glUseProgram(mainShader);
            view = cam.getViewMatrix();
            shaders.setMat4("view", view);

            timeAccumulator -= TIMESTEP;

            /*
            glm::mat4 inverseView = glm::inverse(view);
            glm::vec3 playerPosition = glm::vec3(inverseView[3]);
            std::cout << "Player Position: X = " << playerPosition.x
                << ", Y = " << playerPosition.y
                << ", Z = " << playerPosition.z << std::endl;*/
        }

        //render
        if (WIREFRAME) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        renderer.render(VAO);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        //framebuffer (no post processing chain)
        //set window size to 0 x 0 while minimized
        int windowWidth = 0, windowHeight = 0;
        glfwGetFramebufferSize(window, &windowWidth, &windowHeight);
        framebuffer.renderFinalOutput(basicPostShader, windowWidth, windowHeight, false);

        // (podwojny buffer), sprawdzanie eventow
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &SSBO);

    glDeleteProgram(mainShader);
    glDeleteProgram(basicPostShader);

    glfwTerminate();
}