// =====================================================================
//  BATTLE CHESS 3D  -  C++ / OpenGL 3.3 (GLFW + GLAD + GLM)
//
//  Files:  main.cpp (this)  - window, camera, input, main loop
//          Game.h           - turns, animations, picking, computer opponent thread
//          Hud.h / UI.h     - start menu, on-screen panels and messages, text drawing
//          KeyBattle.h      - keyboard battle logic (who must type what, timers, who wins)
//          BattleHud.h      - drawing of the keyboard battle
//          Castle.h         - the stone hall around the board
//          Renderer.h       - shaders, soldiers, characters
//          SkinnedModel.h   - animated textured characters (needs assimp + stb)
//          ChessLogic.h     - chess rules (castling, en passant, promotion)
//          ChessAI.h        - computer opponent: hill climbing / minimax / alpha-beta (3 levels)
//
//  Controls are shown on the start screen.
// =====================================================================
#include "FileUtil.h"      // keep this first

#include <iostream>
#include <cmath>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Renderer.h"
#include "Game.h"
#include "UI.h"
#include "Hud.h"

// ---------- Window / camera ----------
int screenWidth = 1200;
int screenHeight = 800;
GLFWwindow* gWindow = NULL;

float camYaw = 0.0f;        // 0 = looking from the Blue side
float camPitch = 48.0f;
float camDistance = 14.0f;

bool mouseDragging = false;     // left button is down
bool dragStarted = false;       // ...and the mouse has moved far enough to count as a camera drag
double lastMouseX = 0.0, lastMouseY = 0.0;
double pressX = 0.0, pressY = 0.0;
bool rightClickPending = false;
bool clickPending = false;
double clickX = 0.0, clickY = 0.0;

Game* gGame = NULL;             // so the key callback can reach the game (keyboard battle)

// ---------- Callbacks ----------

// every key press goes to the keyboard battle (a callback sees every press, even very fast typing)
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (action == GLFW_PRESS && gGame != NULL) gGame->battleKey(key);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
    screenWidth = width;
    screenHeight = height;
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) { rightClickPending = true; return; }
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;

    if (action == GLFW_PRESS)
    {
        mouseDragging = true;
        dragStarted = false;
        glfwGetCursorPos(window, &pressX, &pressY);
        lastMouseX = pressX;
        lastMouseY = pressY;
    }
    else if (action == GLFW_RELEASE)
    {
        bool wasDrag = dragStarted;
        mouseDragging = false;
        dragStarted = false;
        if (!wasDrag)           // the mouse stayed (almost) still = it was a click
        {
            double x, y;
            glfwGetCursorPos(window, &x, &y);
            clickPending = true;
            clickX = x;
            clickY = y;
        }
    }
}

void cursor_position_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (!mouseDragging) return;

    // small hand / touchpad movements while clicking must not count as a camera drag
    if (!dragStarted)
    {
        if (std::fabs(xpos - pressX) < 10.0 && std::fabs(ypos - pressY) < 10.0) return;
        dragStarted = true;
        lastMouseX = xpos;
        lastMouseY = ypos;
        return;
    }

    float dx = (float)(xpos - lastMouseX);
    float dy = (float)(ypos - lastMouseY);
    lastMouseX = xpos;
    lastMouseY = ypos;

    camYaw -= dx * 0.4f;
    camPitch += dy * 0.4f;
    camPitch = glm::clamp(camPitch, 5.0f, 89.0f);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camDistance -= (float)yoffset * 0.8f;
    camDistance = glm::clamp(camDistance, 5.0f, 20.0f);
}

// true only on the frame a key goes down
bool keyPressedOnce(int key)
{
    static bool wasDown[GLFW_KEY_LAST + 1] = { false };
    bool down = (glfwGetKey(gWindow, key) == GLFW_PRESS);
    bool pressed = down && !wasDown[key];
    wasDown[key] = down;
    return pressed;
}

// =====================================================================
int main()
{
    if (!glfwInit())
    {
        std::cout << "GLFW initialization failed!" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);           // smooth edges (4x anti-aliasing)

    gWindow = glfwCreateWindow(screenWidth, screenHeight, "Battle Chess 3D", NULL, NULL);
    if (gWindow == NULL)
    {
        std::cout << "Window creation failed!" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(gWindow);
    glfwSwapInterval(1);                       // vsync: smooth motion, no tearing

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "GLAD initialization failed!" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwSetFramebufferSizeCallback(gWindow, framebuffer_size_callback);
    glfwSetMouseButtonCallback(gWindow, mouse_button_callback);
    glfwSetCursorPosCallback(gWindow, cursor_position_callback);
    glfwSetScrollCallback(gWindow, scroll_callback);
    glfwSetKeyCallback(gWindow, key_callback);

    glfwGetFramebufferSize(gWindow, &screenWidth, &screenHeight);
    glViewport(0, 0, screenWidth, screenHeight);
    glEnable(GL_MULTISAMPLE);

    Renderer renderer;
    if (!renderer.init())
    {
        std::cout << "Renderer initialization failed!" << std::endl;
        glfwTerminate();
        return -1;
    }
    renderer.loadModels("models");     // .obj models (models/soldier.obj etc.)
    renderer.loadCharacters("models"); // textured + animated characters (models/characters/<piece>/*.fbx)

    UI ui;
    ui.init();
    Hud hud;

    Game game;
    game.init(gWindow, &renderer);     // starts on the menu screen
    gGame = &game;

    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(gWindow))
    {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        if (dt > 0.05f) dt = 0.05f;

        int winW, winH;
        glfwGetWindowSize(gWindow, &winW, &winH);
        double mouseX, mouseY;
        glfwGetCursorPos(gWindow, &mouseX, &mouseY);
        float uiScaleX = (winW > 0) ? (float)screenWidth / (float)winW : 1.0f;
        float uiScaleY = (winH > 0) ? (float)screenHeight / (float)winH : 1.0f;

        // ---------------- keys ----------------
        if (keyPressedOnce(GLFW_KEY_ESCAPE))
        {
            if (game.inMenu) glfwSetWindowShouldClose(gWindow, true);
            else game.showMenu();
        }

        // during a keyboard battle the letter keys belong to the battle, so these hotkeys are off
        // (keyPressedOnce is still called so its key memory stays correct)
        bool battling = game.isBattling();
        bool keyR = keyPressedOnce(GLFW_KEY_R), keyC = keyPressedOnce(GLFW_KEY_C), keyM = keyPressedOnce(GLFW_KEY_M);
        bool keyO = keyPressedOnce(GLFW_KEY_O), keyU = keyPressedOnce(GLFW_KEY_U);

        if (!battling && !game.inMenu && keyR) game.showMenu();    // restart = back to the start screen

        if (!battling && keyC)
        {
            game.cinematic = !game.cinematic;
            std::cout << (game.cinematic ? "Cinematic camera + slow motion ON" : "Cinematic camera OFF") << std::endl;
        }
        if (!battling && keyM) renderer.toggleModels();
        if (!battling && keyO) renderer.rotateModels();
        if (!battling && keyU) renderer.toggleZUp();

        // ---------------- start screen input ----------------
        int menuAction = Hud::MENU_NONE;
        if (game.inMenu)
        {
            if (keyPressedOnce(GLFW_KEY_DOWN)) hud.menuMove(1);
            if (keyPressedOnce(GLFW_KEY_UP)) hud.menuMove(-1);
            if (keyPressedOnce(GLFW_KEY_LEFT)) hud.changeSelected(-1);     // difficulty, or battle on/off
            if (keyPressedOnce(GLFW_KEY_RIGHT)) hud.changeSelected(1);
            if (keyPressedOnce(GLFW_KEY_ENTER) || keyPressedOnce(GLFW_KEY_KP_ENTER)) menuAction = hud.menuActivate();

            if (clickPending)
            {
                menuAction = hud.menuActionAt((float)clickX * uiScaleX, (float)clickY * uiScaleY);
                clickPending = false;
            }
            rightClickPending = false;
        }

        if (menuAction == Hud::MENU_DIFF_LEFT) hud.changeDifficulty(-1);
        else if (menuAction == Hud::MENU_DIFF_RIGHT) hud.changeDifficulty(1);
        else if (menuAction == Hud::MENU_BATTLE_TOGGLE) hud.keyBattle = !hud.keyBattle;
        else if (menuAction == Hud::MENU_QUIT) glfwSetWindowShouldClose(gWindow, true);
        else if (menuAction == Hud::MENU_PLAY_AI || menuAction == Hud::MENU_TWO_PLAYERS)
        {
            camYaw = 0.0f; camPitch = 48.0f; camDistance = 14.0f;
            game.keyBattleOn = hud.keyBattle;
            game.startPlaying(menuAction == Hud::MENU_PLAY_AI, Hud::levelFor(hud.difficulty));
        }

        // ---------------- camera ----------------
        if (game.inMenu)   // slowly circling around the hall while the menu is open
        {
            camYaw = (float)std::fmod(now * 8.0, 360.0);
            camPitch = 30.0f;
            camDistance = 17.0f;
        }

        float yawRad = glm::radians(camYaw);
        float pitchRad = glm::radians(camPitch);
        V3 userPos(
            camDistance * std::cos(pitchRad) * std::sin(yawRad),
            camDistance * std::sin(pitchRad),
            camDistance * std::cos(pitchRad) * std::cos(yawRad));
        V3 camPos = userPos;
        V3 camTarget(0.0f, 0.0f, 0.0f);
        float fov = 45.0f;

        Game::Shot shot;
        if (game.cinematicShot(shot))
        {
            V3 f = shot.fightDir;
            V3 side(f.z, 0.0f, -f.x);
            V3 toUser(userPos.x - shot.focus.x, 0.0f, userPos.z - shot.focus.z);
            if (glm::dot(side, toUser) < 0.0f) side = side * -1.0f;          // film from the side you are already on

            V3 hdir = glm::normalize(side * 0.85f - f * 0.5f);               // 3/4 view from behind the attacker
            float shotPitch = 0.33f;
            V3 cinePos = shot.focus + hdir * (shot.distance * std::cos(shotPitch));
            cinePos.y = shot.focus.y + shot.distance * std::sin(shotPitch);
            if (cinePos.y < 1.3f) cinePos.y = 1.3f;

            float w = shot.weight;
            float t = (float)glfwGetTime();
            V3 shake(std::sin(t * 53.0f), std::sin(t * 67.0f + 1.0f), std::sin(t * 41.0f + 2.0f));
            shake = shake * (shot.shake * 0.07f);

            camPos = userPos + (cinePos - userPos) * w + shake;
            camTarget = (shot.focus + shake * 0.5f) * w;
            fov = 45.0f + (shot.fov - 45.0f) * w;
        }

        glm::mat4 view = glm::lookAt(camPos, camTarget, V3(0.0f, 1.0f, 0.0f));
        float aspect = (screenHeight > 0) ? (float)screenWidth / (float)screenHeight : 1.0f;
        glm::mat4 projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 120.0f);

        // ---------------- board input ----------------
        game.setView(view, projection, winW, winH, fov);
        if (!game.inMenu)
        {
            if (rightClickPending) game.deselect();
            rightClickPending = false;

            if (clickPending) game.clickAt(clickX, clickY);
            clickPending = false;

            if (!mouseDragging || !dragStarted) game.hoverAt(mouseX, mouseY);   // bright square under the cursor
            else game.clearHover();
        }
        else
            game.clearHover();

        game.update(dt);

        // ---------------- draw ----------------
        renderer.beginFrame(view, projection, camPos);
        game.draw(renderer);

        ui.begin(screenWidth, screenHeight);
        if (game.inMenu)
            hud.drawMenu(ui, screenWidth, screenHeight, (float)now, (float)mouseX * uiScaleX, (float)mouseY * uiScaleY);
        else
            hud.drawGame(ui, screenWidth, screenHeight, (float)now, game);
        ui.end();

        glfwSwapBuffers(gWindow);
        glfwPollEvents();
    }

    game.shutdown();       // wait for the computer's thinking thread to end
    ui.shutdown();
    renderer.shutdown();
    glfwDestroyWindow(gWindow);
    glfwTerminate();
    return 0;
}
