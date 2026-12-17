
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>

#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

constexpr float PI = 3.14159265f;
constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;

constexpr float ROOM_WIDTH = 10.0f;
constexpr float ROOM_HEIGHT = 6.0f;
constexpr float ROOM_DEPTH = 8.0f;

constexpr int OBJECTS_PER_ROOM = 100;

HWND hwnd = nullptr;
HDC hdc = nullptr;
HGLRC hglrc = nullptr;

bool running = true;
bool cullingEnabled = true;

float deltaTime = 0.0f;
DWORD previousTime = 0;
DWORD lastStatsTime = 0;

int renderedObjects = 0;
int culledObjects = 0;
int visibleRooms = 0;
int visiblePortals = 0;
int totalObjects = 0;

float currentFPS = 0.0f;

struct Vec3
{
    float x, y, z;

    Vec3 operator+(const Vec3& v) const
    {
        return { x + v.x, y + v.y, z + v.z };
    }

    Vec3 operator-(const Vec3& v) const
    {
        return { x - v.x, y - v.y, z - v.z };
    }

    Vec3 operator*(float s) const
    {
        return { x * s, y * s, z * s };
    }
};

float Dot(const Vec3& a, const Vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

float Length(const Vec3& v)
{
    return std::sqrt(Dot(v, v));
}

Vec3 Normalize(const Vec3& v)
{
    float len = Length(v);

    if (len < 0.00001f)
        return { 0, 0, 0 };

    return v * (1.0f / len);
}

struct Plane
{
    Vec3 normal;
    float d;

    float Distance(const Vec3& p) const
    {
        return Dot(normal, p) + d;
    }
};

Plane MakePlane(Vec3 a, Vec3 b, Vec3 c, Vec3 inside)
{
    Vec3 normal = Normalize(Cross(b - a, c - a));
    float d = -Dot(normal, a);

    if (Dot(normal, inside) + d < 0.0f)
    {
        normal = normal * -1.0f;
        d = -d;
    }

    return { normal, d };
}

struct Sphere
{
    Vec3 center;
    float radius;
};

struct Object
{
    Sphere bounds;
    int room;
    float color[3];
};

struct Portal
{
    int roomA;
    int roomB;
    std::vector<Vec3> vertices;
};

struct Room
{
    float minZ;
    float maxZ;
    std::vector<int> portals;
};

struct Camera
{
    Vec3 position = { 0, 2, 5 };
    float yaw = 0;
    float pitch = 0;
};

Camera camera;

std::vector<Room> rooms;
std::vector<Portal> portals;
std::vector<Object> objects;

struct Visibility
{
    std::vector<Plane> planes;
};

Vec3 CameraForward()
{
    float yaw = camera.yaw * PI / 180.0f;
    float pitch = camera.pitch * PI / 180.0f;

    return Normalize({
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        -std::cos(yaw) * std::cos(pitch)
    });
}

void SetCamera()
{
    Vec3 forward = CameraForward();
    Vec3 target = camera.position + forward;

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    gluLookAt(
        camera.position.x,
        camera.position.y,
        camera.position.z,
        target.x,
        target.y,
        target.z,
        0, 1, 0
    );
}

void AddPortal(int roomA, int roomB, float z)
{
    Portal portal;

    portal.roomA = roomA;
    portal.roomB = roomB;

    portal.vertices = {
        { -1.5f, 1.2f, z },
        {  1.5f, 1.2f, z },
        {  1.5f, 4.2f, z },
        { -1.5f, 4.2f, z }
    };

    int index = static_cast<int>(portals.size());

    portals.push_back(portal);

    rooms[roomA].portals.push_back(index);
    rooms[roomB].portals.push_back(index);
}

void CreateScene()
{
    rooms.resize(3);

    rooms[0].minZ = 0;
    rooms[0].maxZ = 8;

    rooms[1].minZ = -8;
    rooms[1].maxZ = 0;

    rooms[2].minZ = -16;
    rooms[2].maxZ = -8;

    AddPortal(0, 1, 0);
    AddPortal(1, 2, -8);

    objects.clear();

    for (int room = 0; room < 3; ++room)
    {
        float centerZ = 4.0f - room * 8.0f;

        for (int i = 0; i < OBJECTS_PER_ROOM; ++i)
        {
            float x = -3.6f + (i % 9) * 0.9f;
            float z = centerZ - 3.2f + (i / 9) * 0.55f;

            Object object;

            object.bounds.center = { x, 0.65f, z };
            object.bounds.radius = 0.48f;
            object.room = room;

            object.color[0] = 0.75f - room * 0.15f;
            object.color[1] = 0.35f + room * 0.15f;
            object.color[2] = 0.2f + room * 0.2f;

            objects.push_back(object);
        }
    }

    totalObjects = static_cast<int>(objects.size());
}

int FindCameraRoom()
{
    for (int i = 0; i < static_cast<int>(rooms.size()); ++i)
    {
        if (camera.position.z >= rooms[i].minZ &&
            camera.position.z <= rooms[i].maxZ)
        {
            return i;
        }
    }

    if (camera.position.z > 8)
        return 0;

    return 2;
}

std::vector<Plane> CreateCameraFrustum()
{
    std::vector<Plane> result;

    Vec3 forward = CameraForward();
    Vec3 worldUp = { 0, 1, 0 };

    Vec3 right = Normalize(Cross(forward, worldUp));
    Vec3 up = Normalize(Cross(right, forward));

    float aspect = static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT;
    float halfV = 70.0f * PI / 360.0f;
    float halfH = std::atan(std::tan(halfV) * aspect);

    Vec3 inside = camera.position + forward * 5.0f;

    Vec3 nearCenter = camera.position + forward * 0.1f;
    Vec3 farCenter = camera.position + forward * 100.0f;

    result.push_back(MakePlane(
        nearCenter, nearCenter + up, nearCenter + right, inside));

    result.push_back(MakePlane(
        farCenter, farCenter - up, farCenter - right, inside));

    Vec3 leftDirection = Normalize(
        forward * std::cos(halfH) - right * std::sin(halfH));

    Vec3 rightDirection = Normalize(
        forward * std::cos(halfH) + right * std::sin(halfH));

    Vec3 topDirection = Normalize(
        forward * std::cos(halfV) + up * std::sin(halfV));

    Vec3 bottomDirection = Normalize(
        forward * std::cos(halfV) - up * std::sin(halfV));

    result.push_back({
        Normalize(Cross(worldUp, leftDirection)),
        -Dot(Normalize(Cross(worldUp, leftDirection)), camera.position)
    });

    result.push_back({
        Normalize(Cross(rightDirection, worldUp)),
        -Dot(Normalize(Cross(rightDirection, worldUp)), camera.position)
    });

    result.push_back({
        Normalize(Cross(right, topDirection)),
        -Dot(Normalize(Cross(right, topDirection)), camera.position)
    });

    result.push_back({
        Normalize(Cross(bottomDirection, right)),
        -Dot(Normalize(Cross(bottomDirection, right)), camera.position)
    });

    for (Plane& plane : result)
    {
        if (plane.Distance(inside) < 0)
        {
            plane.normal = plane.normal * -1.0f;
            plane.d = -plane.d;
        }
    }

    return result;
}

std::vector<Vec3> ClipPolygon(
    const std::vector<Vec3>& polygon,
    const Plane& plane)
{
    std::vector<Vec3> output;

    if (polygon.empty())
        return output;

    for (size_t i = 0; i < polygon.size(); ++i)
    {
        Vec3 a = polygon[i];
        Vec3 b = polygon[(i + 1) % polygon.size()];

        float da = plane.Distance(a);
        float db = plane.Distance(b);

        bool insideA = da >= -0.0001f;
        bool insideB = db >= -0.0001f;

        if (insideA && insideB)
        {
            output.push_back(b);
        }
        else if (insideA && !insideB)
        {
            float t = da / (da - db);
            output.push_back(a + (b - a) * t);
        }
        else if (!insideA && insideB)
        {
            float t = da / (da - db);
            output.push_back(a + (b - a) * t);
            output.push_back(b);
        }
    }

    return output;
}

bool SphereVisible(const Sphere& sphere, const Visibility& visibility)
{
    for (const Plane& plane : visibility.planes)
    {
        if (plane.Distance(sphere.center) < -sphere.radius - 0.1f)
            return false;
    }

    return true;
}

bool BuildPortalVisibility(
    const Portal& portal,
    const Visibility& current,
    Visibility& next)
{
    std::vector<Vec3> clipped = portal.vertices;

    for (const Plane& plane : current.planes)
    {
        clipped = ClipPolygon(clipped, plane);

        if (clipped.size() < 3)
            return false;
    }

    Vec3 center = { 0, 0, 0 };

    for (const Vec3& p : clipped)
        center = center + p;

    center = center * (1.0f / clipped.size());

    next = current;

    for (size_t i = 0; i < clipped.size(); ++i)
    {
        Vec3 a = clipped[i];
        Vec3 b = clipped[(i + 1) % clipped.size()];

        next.planes.push_back(
            MakePlane(camera.position, a, b, center)
        );
    }

    return true;
}

void TraverseRoom(
    int roomIndex,
    int previousRoom,
    const Visibility& visibility,
    std::vector<bool>& visible)
{
    if (roomIndex < 0 || roomIndex >= static_cast<int>(rooms.size()))
        return;

    visible[roomIndex] = true;

    for (int portalIndex : rooms[roomIndex].portals)
    {
        const Portal& portal = portals[portalIndex];

        int nextRoom = portal.roomA == roomIndex
            ? portal.roomB
            : portal.roomA;

        if (nextRoom == previousRoom)
            continue;

        if (visible[nextRoom])
            continue;

        Visibility nextVisibility;

        if (!BuildPortalVisibility(portal, visibility, nextVisibility))
            continue;

        ++visiblePortals;

        TraverseRoom(
            nextRoom,
            roomIndex,
            nextVisibility,
            visible
        );
    }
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

    glVertex3f(-0.5f,-0.5f, 0.5f);
    glVertex3f( 0.5f,-0.5f, 0.5f);
    glVertex3f( 0.5f, 0.5f, 0.5f);
    glVertex3f(-0.5f, 0.5f, 0.5f);

    glVertex3f( 0.5f,-0.5f,-0.5f);
    glVertex3f(-0.5f,-0.5f,-0.5f);
    glVertex3f(-0.5f, 0.5f,-0.5f);
    glVertex3f( 0.5f, 0.5f,-0.5f);

    glVertex3f(-0.5f,-0.5f,-0.5f);
    glVertex3f(-0.5f,-0.5f, 0.5f);
    glVertex3f(-0.5f, 0.5f, 0.5f);
    glVertex3f(-0.5f, 0.5f,-0.5f);

    glVertex3f( 0.5f,-0.5f, 0.5f);
    glVertex3f( 0.5f,-0.5f,-0.5f);
    glVertex3f( 0.5f, 0.5f,-0.5f);
    glVertex3f( 0.5f, 0.5f, 0.5f);

    glVertex3f(-0.5f, 0.5f, 0.5f);
    glVertex3f( 0.5f, 0.5f, 0.5f);
    glVertex3f( 0.5f, 0.5f,-0.5f);
    glVertex3f(-0.5f, 0.5f,-0.5f);

    glVertex3f(-0.5f,-0.5f,-0.5f);
    glVertex3f( 0.5f,-0.5f,-0.5f);
    glVertex3f( 0.5f,-0.5f, 0.5f);
    glVertex3f(-0.5f,-0.5f, 0.5f);

    glEnd();
    glPopMatrix();
}

void DrawPortalWall(float z)
{
    // Left and right sections
    DrawBox(-3.25f, 3, z, 3.5f, 6, 0.2f,
            0.45f, 0.45f, 0.48f);

    DrawBox(3.25f, 3, z, 3.5f, 6, 0.2f,
            0.45f, 0.45f, 0.48f);

    // Bottom and top sections
    DrawBox(0, 0.6f, z, 3, 1.2f, 0.2f,
            0.45f, 0.45f, 0.48f);

    DrawBox(0, 5.1f, z, 3, 1.8f, 0.2f,
            0.45f, 0.45f, 0.48f);
}

void DrawRoomGeometry(int room)
{
    float centerZ = 4.0f - room * 8.0f;

    DrawBox(0, 0, centerZ, 10, 0.2f, 8,
            0.3f, 0.3f, 0.34f);

    DrawBox(0, 6, centerZ, 10, 0.2f, 8,
            0.2f, 0.2f, 0.24f);

    DrawBox(-5, 3, centerZ, 0.2f, 6, 8,
            0.4f, 0.4f, 0.44f);

    DrawBox(5, 3, centerZ, 0.2f, 6, 8,
            0.4f, 0.4f, 0.44f);

    // Front wall
    if (room == 0)
    {
        DrawBox(0, 3, 8, 10, 6, 0.2f,
                0.5f, 0.3f, 0.3f);
    }
    else
    {
        DrawPortalWall(centerZ + 4);
    }

    // Back wall
    if (room == 2)
    {
        DrawBox(0, 3, -16, 10, 6, 0.2f,
                0.3f, 0.35f, 0.5f);
    }
    else
    {
        DrawPortalWall(centerZ - 4);
    }
}

void DrawObjects(
    int room,
    const Visibility& visibility,
    GLUquadric* quadric)
{
    for (const Object& object : objects)
    {
        if (object.room != room)
            continue;

        bool visible = SphereVisible(object.bounds, visibility);

        if (cullingEnabled && !visible)
        {
            ++culledObjects;
            continue;
        }

        ++renderedObjects;

        glColor3f(
            object.color[0],
            object.color[1],
            object.color[2]
        );

        glPushMatrix();

        glTranslatef(
            object.bounds.center.x,
            object.bounds.center.y,
            object.bounds.center.z
        );

        // Detailed geometry creates a measurable rendering load.
        gluSphere(
            quadric,
            object.bounds.radius,
            36,
            36
        );

        glPopMatrix();
    }
}

void UpdateWindowTitle()
{
    DWORD now = GetTickCount();

    if (now - lastStatsTime < 300)
        return;

    float seconds = (now - lastStatsTime) / 1000.0f;

    if (seconds > 0)
        currentFPS = 1.0f / deltaTime;

    std::ostringstream title;

    title << "Portal Culling | "
          << (cullingEnabled ? "ON" : "OFF")
          << " | FPS: " << static_cast<int>(currentFPS)
          << " | Rendered: " << renderedObjects
          << " | Culled: " << culledObjects
          << " | Rooms: " << visibleRooms
          << " | Portals: " << visiblePortals;

    SetWindowTextA(hwnd, title.str().c_str());

    lastStatsTime = now;
}

void DrawScene()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    gluPerspective(
        70.0,
        static_cast<double>(WINDOW_WIDTH) / WINDOW_HEIGHT,
        0.1,
        100.0
    );

    SetCamera();

    renderedObjects = 0;
    culledObjects = 0;
    visibleRooms = 0;
    visiblePortals = 0;

    std::vector<bool> visible(rooms.size(), false);

    Visibility initial;
    initial.planes = CreateCameraFrustum();

    int startRoom = FindCameraRoom();

    if (cullingEnabled)
    {
        TraverseRoom(
            startRoom,
            -1,
            initial,
            visible
        );
    }
    else
    {
        for (size_t i = 0; i < visible.size(); ++i)
            visible[i] = true;
    }

    GLUquadric* quadric = gluNewQuadric();

    for (int i = 0; i < static_cast<int>(rooms.size()); ++i)
    {
        if (!visible[i])
            continue;

        ++visibleRooms;

        DrawRoomGeometry(i);

        DrawObjects(i, initial, quadric);
    }

    // Note: portal-specific object frusta are refined in the next step.

    gluDeleteQuadric(quadric);

    UpdateWindowTitle();

    SwapBuffers(hdc);
}

void UpdateCamera()
{
    float speed = 5.0f * deltaTime;
    float yaw = camera.yaw * PI / 180.0f;

    Vec3 forward = {
        std::sin(yaw), 0, -std::cos(yaw)
    };

    Vec3 right = {
        std::cos(yaw), 0, std::sin(yaw)
    };

    if (GetAsyncKeyState('W') & 0x8000)
        camera.position = camera.position + forward * speed;

    if (GetAsyncKeyState('S') & 0x8000)
        camera.position = camera.position - forward * speed;

    if (GetAsyncKeyState('A') & 0x8000)
        camera.position = camera.position - right * speed;

    if (GetAsyncKeyState('D') & 0x8000)
        camera.position = camera.position + right * speed;

    if (GetAsyncKeyState(VK_SPACE) & 0x8000)
        camera.position.y += speed;

    if (GetAsyncKeyState(VK_CONTROL) & 0x8000)
        camera.position.y -= speed;

    if (GetAsyncKeyState(VK_LEFT) & 0x8000)
        camera.yaw -= 80.0f * deltaTime;

    if (GetAsyncKeyState(VK_RIGHT) & 0x8000)
        camera.yaw += 80.0f * deltaTime;

    if (GetAsyncKeyState(VK_UP) & 0x8000)
        camera.pitch += 60.0f * deltaTime;

    if (GetAsyncKeyState(VK_DOWN) & 0x8000)
        camera.pitch -= 60.0f * deltaTime;

    camera.pitch = std::clamp(camera.pitch, -85.0f, 85.0f);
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
                return 0;
            }

            if (wParam == 'P' && !(lParam & (1 << 30)))
            {
                cullingEnabled = !cullingEnabled;
                return 0;
            }

            return 0;
    }

    return DefWindowProcA(window, message, wParam, lParam);
}

bool CreateOpenGLWindow(HINSTANCE instance)
{
    WNDCLASSA wc = {};

    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "PortalCullingWindow";

    RegisterClassA(&wc);

    hwnd = CreateWindowA(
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

    CreateScene();

    MSG message = {};

    previousTime = GetTickCount();
    lastStatsTime = previousTime;

    while (running)
    {
        while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }

        DWORD now = GetTickCount();

        deltaTime = (now - previousTime) / 1000.0f;
        previousTime = now;

        if (deltaTime > 0.1f)
            deltaTime = 0.1f;

        if (deltaTime > 0.0001f)
            currentFPS = 1.0f / deltaTime;

        UpdateCamera();
        DrawScene();
    }

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(hglrc);

    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);

    return 0;
}
