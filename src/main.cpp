
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>

#include <cmath>
#include <string>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;

HDC hdc = nullptr;
HGLRC hglrc = nullptr;
HWND hwnd = nullptr;

bool running = true;

struct Camera
{
    float x = 0.0f;
    float y = 2.0f;
    float z = 5.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
};

Camera camera;

bool cullingEnabled = true;

float deltaTime = 0.0f;
DWORD previousTime = 0;

void SetCamera()
{
    float yaw = camera.yaw * 3.14159265f / 180.0f;
    float pitch = camera.pitch * 3.14159265f / 180.0f;

    float dx = sinf(yaw) * cosf(pitch);
    float dy = sinf(pitch);
    float dz = -cosf(yaw) * cosf(pitch);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    gluLookAt(
        camera.x, camera.y, camera.z,
        camera.x + dx, camera.y + dy, camera.z + dz,
        0.0, 1.0, 0.0
    );
}

void DrawBox(
    float x, float y, float z,
    float sx, float sy, float sz,
    float r, float g, float b)
{
    glColor3f(r, g, b);

    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);

    glBegin(GL_QUADS);

    // Front
    glVertex3f(-0.5f, -0.5f,  0.5f);
    glVertex3f( 0.5f, -0.5f,  0.5f);
    glVertex3f( 0.5f,  0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f,  0.5f);

    // Back
    glVertex3f( 0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f,  0.5f, -0.5f);
    glVertex3f( 0.5f,  0.5f, -0.5f);

    // Left
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f, -0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f, -0.5f);

    // Right
    glVertex3f(0.5f, -0.5f,  0.5f);
    glVertex3f(0.5f, -0.5f, -0.5f);
    glVertex3f(0.5f,  0.5f, -0.5f);
    glVertex3f(0.5f,  0.5f,  0.5f);

    // Top
    glVertex3f(-0.5f, 0.5f,  0.5f);
    glVertex3f( 0.5f, 0.5f,  0.5f);
    glVertex3f( 0.5f, 0.5f, -0.5f);
    glVertex3f(-0.5f, 0.5f, -0.5f);

    // Bottom
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f( 0.5f, -0.5f, -0.5f);
    glVertex3f( 0.5f, -0.5f,  0.5f);
    glVertex3f(-0.5f, -0.5f,  0.5f);

    glEnd();

    glPopMatrix();
}

void DrawRoom(float z, float r, float g, float b)
{
    // Floor
    DrawBox(0, 0, z, 10, 0.2f, 8, 0.35f, 0.35f, 0.38f);

    // Ceiling
    DrawBox(0, 6, z, 10, 0.2f, 8, 0.25f, 0.25f, 0.28f);

    // Side walls
    DrawBox(-5, 3, z, 0.2f, 6, 8, r, g, b);
    DrawBox( 5, 3, z, 0.2f, 6, 8, r, g, b);
}

void DrawScene()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    gluPerspective(
        70.0,
        static_cast<double>(WINDOW_WIDTH) / WINDOW_HEIGHT,
        0.1,
        200.0
    );

    SetCamera();

    glEnable(GL_DEPTH_TEST);

    // Three connected rooms
    DrawRoom(4, 0.65f, 0.25f, 0.25f);
    DrawRoom(-4, 0.25f, 0.55f, 0.25f);
    DrawRoom(-12, 0.25f, 0.35f, 0.7f);

    // End walls
    DrawBox(0, 3, 8, 10, 6, 0.2f, 0.7f, 0.25f, 0.25f);
    DrawBox(0, 3, -16, 10, 6, 0.2f, 0.25f, 0.35f, 0.7f);

    // Temporary doorways: opening visualization
    // The portal traversal and object culling will be added next.
    for (int i = 0; i < 2; ++i)
    {
        float z = -i * 8.0f;

        DrawBox(-3.25f, 3, z, 3.5f, 6, 0.2f,
                0.45f, 0.45f, 0.48f);

        DrawBox(3.25f, 3, z, 3.5f, 6, 0.2f,
                0.45f, 0.45f, 0.48f);

        DrawBox(0, 4.8f, z, 3, 2.4f, 0.2f,
                0.45f, 0.45f, 0.48f);

        DrawBox(0, 0.6f, z, 3, 1.2f, 0.2f,
                0.45f, 0.45f, 0.48f);
    }

    // Temporary objects
    GLUquadric* quadric = gluNewQuadric();

    for (int room = 0; room < 3; ++room)
    {
        float roomZ = 4.0f - room * 8.0f;

        for (int x = -3; x <= 3; ++x)
        {
            for (int z = -2; z <= 2; ++z)
            {
                glPushMatrix();

                glTranslatef(
                    x * 1.2f,
                    0.8f,
                    roomZ + z * 1.2f
                );

                glColor3f(
                    0.8f - room * 0.15f,
                    0.4f + room * 0.1f,
                    0.2f + room * 0.2f
                );

                gluSphere(quadric, 0.35, 24, 24);

                glPopMatrix();
            }
        }
    }

    gluDeleteQuadric(quadric);

    SwapBuffers(hdc);
}

void UpdateCamera()
{
    float speed = 5.0f * deltaTime;
    float yaw = camera.yaw * 3.14159265f / 180.0f;

    float forwardX = sinf(yaw);
    float forwardZ = -cosf(yaw);

    float rightX = cosf(yaw);
    float rightZ = sinf(yaw);

    if (GetAsyncKeyState('W') & 0x8000)
    {
        camera.x += forwardX * speed;
        camera.z += forwardZ * speed;
    }

    if (GetAsyncKeyState('S') & 0x8000)
    {
        camera.x -= forwardX * speed;
        camera.z -= forwardZ * speed;
    }

    if (GetAsyncKeyState('A') & 0x8000)
    {
        camera.x -= rightX * speed;
        camera.z -= rightZ * speed;
    }

    if (GetAsyncKeyState('D') & 0x8000)
    {
        camera.x += rightX * speed;
        camera.z += rightZ * speed;
    }

    if (GetAsyncKeyState(VK_SPACE) & 0x8000)
        camera.y += speed;

    if (GetAsyncKeyState(VK_CONTROL) & 0x8000)
        camera.y -= speed;

    if (GetAsyncKeyState(VK_LEFT) & 0x8000)
        camera.yaw -= 80.0f * deltaTime;

    if (GetAsyncKeyState(VK_RIGHT) & 0x8000)
        camera.yaw += 80.0f * deltaTime;

    if (GetAsyncKeyState(VK_UP) & 0x8000)
        camera.pitch += 60.0f * deltaTime;

    if (GetAsyncKeyState(VK_DOWN) & 0x8000)
        camera.pitch -= 60.0f * deltaTime;

    if (camera.pitch > 85.0f) camera.pitch = 85.0f;
    if (camera.pitch < -85.0f) camera.pitch = -85.0f;
}

LRESULT CALLBACK WindowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    switch (message)
    {
        case WM_CLOSE:
            running = false;
            PostQuitMessage(0);
            return 0;

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE)
            {
                running = false;
                PostQuitMessage(0);
            }
            return 0;
    }

    return DefWindowProc(window, message, wParam, lParam);
}

bool CreateOpenGLWindow(HINSTANCE instance)
{
    WNDCLASS wc = {};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "PortalCullingWindow";

    RegisterClass(&wc);

    hwnd = CreateWindow(
        wc.lpszClassName,
        "Portal Culling",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        100, 100,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        nullptr, nullptr,
        instance, nullptr
    );

    if (!hwnd)
        return false;

    hdc = GetDC(hwnd);

    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW |
                  PFD_SUPPORT_OPENGL |
                  PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int format = ChoosePixelFormat(hdc, &pfd);

    if (!format || !SetPixelFormat(hdc, format, &pfd))
        return false;

    hglrc = wglCreateContext(hdc);

    if (!hglrc || !wglMakeCurrent(hdc, hglrc))
        return false;

    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);

    return true;
}

int WINAPI WinMain(
    HINSTANCE instance,
    HINSTANCE,
    LPSTR,
    int)
{
    if (!CreateOpenGLWindow(instance))
        return -1;

    MSG message = {};

    previousTime = GetTickCount();

    while (running)
    {
        while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }

        DWORD currentTime = GetTickCount();

        deltaTime = (currentTime - previousTime) / 1000.0f;
        previousTime = currentTime;

        if (deltaTime > 0.1f)
            deltaTime = 0.1f;

        UpdateCamera();
        DrawScene();
    }

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(hglrc);
    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);

    return 0;
}
