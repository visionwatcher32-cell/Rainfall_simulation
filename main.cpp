#include <GL/freeglut.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr int kSceneWidth = 1000;
constexpr int kWindowWidth = 1200;
constexpr int kWindowHeight = 700;
constexpr int kMaxRaindrops = 500;
constexpr float kMaxWindSpeed = 180.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kGroundY = 158.0f;

struct Raindrop {
    float x;
    float y;
    float length;
    float speed;
};

struct Cloud {
    float x;
    float y;
    float scale;
    float speed;
};

struct Ripple {
    float x;
    float y;
    float age;
    float lifetime;
    float radius;
    bool active;
};

struct Puddle {
    float x;
    float y;
    float width;
};

std::mt19937 gRandom(static_cast<unsigned int>(std::time(nullptr)));
std::array<Raindrop, kMaxRaindrops> gRaindrops;
std::array<Ripple, 32> gRipples;
std::array<Puddle, 5> gPuddles = {{
    {180.0f, 160.0f, 42.0f}, {340.0f, 157.0f, 54.0f},
    {600.0f, 158.0f, 46.0f}, {790.0f, 158.0f, 62.0f},
    {940.0f, 160.0f, 38.0f}
}};
std::array<Cloud, 4> gClouds = {{
    {-60.0f, 545.0f, 1.00f, 13.0f},
    {260.0f, 590.0f, 0.84f, 9.0f},
    {610.0f, 535.0f, 1.12f, 11.0f},
    {960.0f, 600.0f, 0.78f, 7.0f}
}};

float gRainLevel = 340.0f;
float gRainTarget = 340.0f;
float gWind = 70.0f;
float gWindTarget = 70.0f;
float gRainbowUserVisibility = 1.0f;
float gRainbowVisibility = 1.0f;
float gSunVisibility = 0.0f;
int gLastTime = 0;
bool gPaused = false;
bool gDraggingRainSlider = false;
bool gDraggingWindSlider = false;
bool gDraggingRainbowSlider = false;

float randomFloat(float low, float high) {
    std::uniform_real_distribution<float> distribution(low, high);
    return distribution(gRandom);
}

float clamp01(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

void setColor(float red, float green, float blue, float alpha = 1.0f) {
    glColor4f(red, green, blue, alpha);
}

void drawRect(float left, float bottom, float right, float top,
              float red, float green, float blue, float alpha = 1.0f) {
    setColor(red, green, blue, alpha);
    glBegin(GL_QUADS);
    glVertex2f(left, bottom);
    glVertex2f(right, bottom);
    glVertex2f(right, top);
    glVertex2f(left, top);
    glEnd();
}

void drawCircle(float x, float y, float radius,
                float red, float green, float blue, float alpha = 1.0f,
                int segments = 32) {
    setColor(red, green, blue, alpha);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= segments; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) /
                            static_cast<float>(segments);
        glVertex2f(x + std::cos(angle) * radius,
                   y + std::sin(angle) * radius);
    }
    glEnd();
}

void drawEllipse(float x, float y, float radiusX, float radiusY,
                 float red, float green, float blue, float alpha = 1.0f) {
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glScalef(radiusX, radiusY, 1.0f);
    drawCircle(0.0f, 0.0f, 1.0f, red, green, blue, alpha, 36);
    glPopMatrix();
}

void drawSky() {
    glBegin(GL_QUADS);
    setColor(0.20f, 0.35f, 0.56f);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(static_cast<float>(kSceneWidth), 0.0f);
    setColor(0.55f, 0.69f, 0.79f);
    glVertex2f(static_cast<float>(kSceneWidth), 340.0f);
    glVertex2f(0.0f, 340.0f);

    setColor(0.55f, 0.69f, 0.79f);
    glVertex2f(0.0f, 340.0f);
    glVertex2f(static_cast<float>(kSceneWidth), 340.0f);
    setColor(0.24f, 0.39f, 0.61f);
    glVertex2f(static_cast<float>(kSceneWidth), 700.0f);
    glVertex2f(0.0f, 700.0f);
    glEnd();

    // Fine points soften the hazy sky and demonstrate GL_POINTS.
    glPointSize(1.5f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 75; ++i) {
        const float x = static_cast<float>((i * 137 + 41) % kSceneWidth);
        const float y = 290.0f + static_cast<float>((i * 83 + 17) % 400);
        setColor(0.82f, 0.90f, 0.94f, 0.07f);
        glVertex2f(x, y);
    }
    glEnd();
}

void drawRainbow() {
    static const std::array<std::array<float, 3>, 7> colors = {{
        {{0.96f, 0.16f, 0.20f}}, {{1.00f, 0.48f, 0.12f}},
        {{1.00f, 0.84f, 0.16f}}, {{0.23f, 0.76f, 0.38f}},
        {{0.18f, 0.48f, 0.91f}}, {{0.28f, 0.27f, 0.68f}},
        {{0.61f, 0.35f, 0.76f}}
    }};

    const float weatherFactor = clamp01(1.0f - gRainLevel / 560.0f);
    const float alpha = gRainbowVisibility * gRainbowUserVisibility *
                        (0.12f + weatherFactor * 0.72f);
    if (alpha < 0.015f) {
        return;
    }

    const float centerX = 670.0f;
    const float centerY = 148.0f;
    const float outerRadius = 405.0f;
    const float bandWidth = 15.0f;
    for (std::size_t band = 0; band < colors.size(); ++band) {
        const float outer = outerRadius - static_cast<float>(band) * bandWidth;
        const float inner = outer - bandWidth + 1.0f;
        glBegin(GL_TRIANGLE_STRIP);
        for (int step = 0; step <= 120; ++step) {
            const float angle = kPi * static_cast<float>(step) / 120.0f;
            const float x = std::cos(angle);
            const float y = std::sin(angle);
            setColor(colors[band][0], colors[band][1], colors[band][2], alpha);
            glVertex2f(centerX + x * outer, centerY + y * outer);
            glVertex2f(centerX + x * inner, centerY + y * inner);
        }
        glEnd();
    }
}

void drawSunlight() {
    const float clearFactor = clamp01(1.0f - gRainLevel / 480.0f);
    const float alpha = gSunVisibility * (0.035f + clearFactor * 0.10f);
    if (alpha < 0.008f) {
        return;
    }

    const float originX = 790.0f;
    const float originY = 510.0f;
    const std::array<float, 5> endX = {{520.0f, 625.0f, 725.0f, 840.0f, 930.0f}};
    for (std::size_t i = 0; i < endX.size(); ++i) {
        const float spread = 22.0f + static_cast<float>(i % 2) * 13.0f;
        glBegin(GL_TRIANGLES);
        setColor(1.0f, 0.89f, 0.54f, alpha);
        glVertex2f(originX, originY);
        glVertex2f(endX[i] - spread, 165.0f);
        glVertex2f(endX[i] + spread, 165.0f);
        glEnd();
    }
}

void drawHills() {
    // Distant blue-green ridges, built as smooth triangle strips.
    glBegin(GL_TRIANGLE_STRIP);
    for (int x = 0; x <= kSceneWidth; x += 10) {
        const float fx = static_cast<float>(x);
        const float peak = 265.0f + 36.0f * std::sin(fx * 0.008f) +
                           18.0f * std::sin(fx * 0.019f + 1.1f);
        setColor(0.28f, 0.48f, 0.54f);
        glVertex2f(fx, 148.0f);
        setColor(0.35f, 0.55f, 0.59f);
        glVertex2f(fx, peak);
    }
    glEnd();

    glBegin(GL_TRIANGLE_STRIP);
    for (int x = 0; x <= kSceneWidth; x += 10) {
        const float fx = static_cast<float>(x);
        const float peak = 208.0f + 26.0f * std::sin(fx * 0.010f + 1.7f) +
                           17.0f * std::sin(fx * 0.022f);
        setColor(0.27f, 0.48f, 0.34f);
        glVertex2f(fx, 145.0f);
        setColor(0.38f, 0.61f, 0.40f);
        glVertex2f(fx, peak);
    }
    glEnd();

    // Foreground meadow.
    glBegin(GL_TRIANGLE_STRIP);
    for (int x = 0; x <= kSceneWidth; x += 8) {
        const float fx = static_cast<float>(x);
        const float edge = 164.0f + 10.0f * std::sin(fx * 0.010f + 0.4f) +
                           5.0f * std::sin(fx * 0.031f);
        setColor(0.13f, 0.39f, 0.20f);
        glVertex2f(fx, 0.0f);
        setColor(0.29f, 0.55f, 0.26f);
        glVertex2f(fx, edge);
    }
    glEnd();

    // A soft strip of wet earth at the bottom of the meadow.
    glBegin(GL_QUADS);
    setColor(0.14f, 0.31f, 0.20f, 0.75f);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(1000.0f, 0.0f);
    setColor(0.24f, 0.40f, 0.22f, 0.0f);
    glVertex2f(1000.0f, 42.0f);
    glVertex2f(0.0f, 42.0f);
    glEnd();
}

void drawPuddles() {
    for (const Puddle& puddle : gPuddles) {
        drawEllipse(puddle.x, puddle.y, puddle.width, 7.0f,
                    0.17f, 0.35f, 0.44f, 0.52f);
        drawEllipse(puddle.x - 3.0f, puddle.y + 2.0f,
                    puddle.width * 0.70f, 2.0f,
                    0.68f, 0.81f, 0.80f, 0.36f);
        glBegin(GL_LINE_LOOP);
        setColor(0.70f, 0.84f, 0.83f, 0.26f);
        for (int i = 0; i < 36; ++i) {
            const float angle = 2.0f * kPi * static_cast<float>(i) / 36.0f;
            glVertex2f(puddle.x + std::cos(angle) * puddle.width,
                       puddle.y + std::sin(angle) * 6.0f);
        }
        glEnd();
    }

    for (const Ripple& ripple : gRipples) {
        if (!ripple.active) {
            continue;
        }
        const float progress = clamp01(ripple.age / ripple.lifetime);
        const float alpha = (1.0f - progress) * 0.72f;
        glBegin(GL_LINE_LOOP);
        setColor(0.78f, 0.91f, 0.93f, alpha);
        for (int i = 0; i < 32; ++i) {
            const float angle = 2.0f * kPi * static_cast<float>(i) / 32.0f;
            glVertex2f(ripple.x + std::cos(angle) * ripple.radius,
                       ripple.y + std::sin(angle) * ripple.radius * 0.24f);
        }
        glEnd();
    }
}

void drawTree(float x, float baseY, float scale) {
    glPushMatrix();
    glTranslatef(x, baseY, 0.0f);
    glScalef(scale, scale, 1.0f);

    drawRect(-8.0f, 0.0f, 8.0f, 80.0f, 0.34f, 0.20f, 0.12f);
    drawRect(-3.0f, 4.0f, 2.0f, 77.0f, 0.49f, 0.30f, 0.17f);
    drawCircle(-27.0f, 82.0f, 30.0f, 0.10f, 0.36f, 0.18f);
    drawCircle(11.0f, 101.0f, 37.0f, 0.13f, 0.43f, 0.21f);
    drawCircle(41.0f, 78.0f, 29.0f, 0.16f, 0.48f, 0.22f);
    drawCircle(0.0f, 70.0f, 33.0f, 0.12f, 0.40f, 0.19f);
    drawCircle(13.0f, 111.0f, 16.0f, 0.31f, 0.57f, 0.28f, 0.66f);
    glPopMatrix();
}

void drawHouse() {
    // Drop shadow, walls and warm plaster.
    glBegin(GL_POLYGON);
    setColor(0.11f, 0.27f, 0.16f, 0.36f);
    glVertex2f(420.0f, 157.0f);
    glVertex2f(630.0f, 157.0f);
    glVertex2f(614.0f, 148.0f);
    glVertex2f(432.0f, 148.0f);
    glEnd();

    drawRect(448.0f, 159.0f, 598.0f, 293.0f, 0.85f, 0.66f, 0.43f);
    drawRect(448.0f, 159.0f, 463.0f, 293.0f, 0.94f, 0.77f, 0.54f);
    drawRect(463.0f, 159.0f, 598.0f, 169.0f, 0.74f, 0.52f, 0.34f);

    // Roof and eaves.
    glBegin(GL_TRIANGLES);
    setColor(0.35f, 0.18f, 0.15f);
    glVertex2f(428.0f, 287.0f);
    glVertex2f(524.0f, 374.0f);
    glVertex2f(618.0f, 287.0f);
    glVertex2f(428.0f, 287.0f);
    glVertex2f(524.0f, 348.0f);
    glVertex2f(447.0f, 278.0f);

    glVertex2f(524.0f, 374.0f);
    glVertex2f(618.0f, 287.0f);
    glVertex2f(600.0f, 278.0f);
    glVertex2f(524.0f, 374.0f);
    glVertex2f(600.0f, 278.0f);
    glVertex2f(524.0f, 348.0f);
    glEnd();
    glBegin(GL_LINES);
    setColor(0.61f, 0.35f, 0.23f);
    glLineWidth(3.0f);
    glVertex2f(432.0f, 285.0f);
    glVertex2f(617.0f, 285.0f);
    glVertex2f(524.0f, 368.0f);
    glVertex2f(524.0f, 350.0f);
    glEnd();
    glLineWidth(1.0f);

    // Door, step, and brass handle.
    drawRect(503.0f, 159.0f, 546.0f, 247.0f, 0.34f, 0.20f, 0.13f);
    drawRect(508.0f, 164.0f, 541.0f, 242.0f, 0.48f, 0.29f, 0.17f);
    drawCircle(536.0f, 200.0f, 2.5f, 0.95f, 0.75f, 0.32f, 1.0f, 16);
    drawRect(494.0f, 156.0f, 554.0f, 163.0f, 0.66f, 0.48f, 0.31f);

    // Two blue windows with frames and mullions.
    const std::array<float, 2> windowX = {{466.0f, 561.0f}};
    for (float x : windowX) {
        drawRect(x, 211.0f, x + 26.0f, 252.0f, 0.31f, 0.20f, 0.14f);
        drawRect(x + 3.0f, 214.0f, x + 23.0f, 249.0f,
                 0.43f, 0.72f, 0.77f);
        drawRect(x + 12.0f, 214.0f, x + 14.0f, 249.0f,
                 0.90f, 0.79f, 0.58f);
        drawRect(x + 3.0f, 230.0f, x + 23.0f, 232.0f,
                 0.90f, 0.79f, 0.58f);
        glBegin(GL_LINE_LOOP);
        setColor(0.95f, 0.82f, 0.60f);
        glVertex2f(x, 211.0f);
        glVertex2f(x + 26.0f, 211.0f);
        glVertex2f(x + 26.0f, 252.0f);
        glVertex2f(x, 252.0f);
        glEnd();
    }

    // Chimney and a little mossy foundation.
    drawRect(565.0f, 328.0f, 585.0f, 365.0f, 0.45f, 0.25f, 0.20f);
    drawRect(561.0f, 360.0f, 589.0f, 368.0f, 0.59f, 0.32f, 0.23f);
    drawRect(438.0f, 155.0f, 609.0f, 162.0f, 0.38f, 0.48f, 0.25f);
}

void drawCloudShape() {
    // Local coordinates let each cloud drift and scale as a single object.
    drawEllipse(-34.0f, 0.0f, 57.0f, 25.0f, 0.23f, 0.31f, 0.39f, 0.94f);
    drawEllipse(23.0f, -2.0f, 61.0f, 28.0f, 0.20f, 0.29f, 0.38f, 0.96f);
    drawEllipse(75.0f, 0.0f, 48.0f, 23.0f, 0.23f, 0.32f, 0.40f, 0.94f);
    drawEllipse(-2.0f, 19.0f, 38.0f, 31.0f, 0.34f, 0.43f, 0.51f, 0.98f);
    drawEllipse(44.0f, 24.0f, 43.0f, 35.0f, 0.37f, 0.46f, 0.54f, 0.98f);
    drawEllipse(83.0f, 15.0f, 31.0f, 26.0f, 0.31f, 0.40f, 0.49f, 0.98f);
    drawEllipse(20.0f, 31.0f, 24.0f, 9.0f, 0.52f, 0.60f, 0.65f, 0.54f);
}

void drawClouds() {
    for (const Cloud& cloud : gClouds) {
        glPushMatrix();
        glTranslatef(cloud.x, cloud.y, 0.0f);
        glScalef(cloud.scale, cloud.scale, 1.0f);
        drawCloudShape();
        glPopMatrix();
    }
}

void drawRain() {
    const int activeCount = std::max(0, std::min(kMaxRaindrops,
        static_cast<int>(gRainLevel)));
    glLineWidth(1.4f);
    for (int i = 0; i < activeCount; ++i) {
        const Raindrop& drop = gRaindrops[static_cast<std::size_t>(i)];
        const float angle = std::atan2(gWind, drop.speed) * 180.0f / kPi;
        glPushMatrix();
        glTranslatef(drop.x, drop.y, 0.0f);
        glRotatef(angle, 0.0f, 0.0f, 1.0f);
        glBegin(GL_LINES);
        setColor(0.69f, 0.84f, 0.93f, 0.56f);
        glVertex2f(0.0f, 0.0f);
        setColor(0.79f, 0.91f, 0.97f, 0.77f);
        glVertex2f(0.0f, -drop.length);
        glEnd();
        glPopMatrix();
    }
    glLineWidth(1.0f);
}

void drawGrassDetails() {
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = 0; i < 130; ++i) {
        const float x = static_cast<float>((i * 73 + 19) % kSceneWidth);
        const float y = 15.0f + static_cast<float>((i * 47 + 11) % 133);
        const float height = 4.0f + static_cast<float>(i % 5);
        setColor(0.48f, 0.69f, 0.33f, 0.55f);
        glVertex2f(x, y);
        glVertex2f(x - 2.0f, y + height);
    }
    glEnd();
}

void drawText(float x, float y, const std::string& text,
              void* font = GLUT_BITMAP_8_BY_13) {
    setColor(0.92f, 0.96f, 0.96f);
    glRasterPos2f(x, y);
    for (unsigned char character : text) {
        glutBitmapCharacter(font, character);
    }
}

void drawHud() {
    drawRect(16.0f, 558.0f, 324.0f, 684.0f, 0.025f, 0.065f, 0.11f, 0.72f);
    drawText(29.0f, 661.0f, "VILLAGE WEATHER", GLUT_BITMAP_HELVETICA_18);
    drawText(29.0f, 640.0f,
             "Rain: " + std::to_string(static_cast<int>(gRainLevel)) +
             " / 500    Wind: " + (gWind >= 0.0f ? "right " : "left ") +
             std::to_string(static_cast<int>(std::fabs(gWind) * 10.0f)));
    const std::string weather = gRainLevel > 360.0f ? "HEAVY RAIN" :
                                (gRainLevel > 100.0f ? "LIGHT RAIN" : "CLEARING");
    drawText(29.0f, 616.0f, "Weather: " + weather);
    drawText(29.0f, 594.0f, "Use the weather panel on the right");
    if (gPaused) {
        drawRect(420.0f, 329.0f, 580.0f, 373.0f, 0.02f, 0.05f, 0.08f, 0.70f);
        drawText(455.0f, 350.0f, "PAUSED", GLUT_BITMAP_HELVETICA_18);
    }
}

void drawControlButton(float left, float bottom, float right, float top,
                       const std::string& label, bool active = false) {
    drawRect(left, bottom, right, top,
             active ? 0.16f : 0.12f,
             active ? 0.47f : 0.21f,
             active ? 0.42f : 0.30f, 0.98f);
    glBegin(GL_LINE_LOOP);
    setColor(0.52f, 0.73f, 0.76f, 0.72f);
    glVertex2f(left, bottom);
    glVertex2f(right, bottom);
    glVertex2f(right, top);
    glVertex2f(left, top);
    glEnd();
    const float textWidth = static_cast<float>(label.size()) * 8.0f;
    drawText((left + right - textWidth) * 0.5f,
             bottom + (top - bottom - 13.0f) * 0.5f + 2.0f, label);
}

void drawSlider(float left, float right, float y, float value, float minimum,
                float maximum, bool signedScale = false) {
    const float center = (left + right) * 0.5f;
    drawRect(left, y - 4.0f, right, y + 4.0f, 0.10f, 0.17f, 0.22f);
    if (signedScale) {
        drawRect(left, y - 4.0f, center, y + 4.0f, 0.24f, 0.37f, 0.44f);
        drawRect(center, y - 4.0f, right, y + 4.0f, 0.24f, 0.37f, 0.44f);
        drawRect(center - 1.0f, y - 8.0f, center + 1.0f, y + 8.0f,
                 0.76f, 0.83f, 0.82f);
    }

    const float normalized = clamp01((value - minimum) / (maximum - minimum));
    const float knobX = left + normalized * (right - left);
    const float fillStart = signedScale
        ? (value < 0.0f ? knobX : center) : left;
    const float fillEnd = signedScale
        ? (value < 0.0f ? center : knobX) : knobX;
    drawRect(fillStart, y - 3.0f, fillEnd, y + 3.0f, 0.27f, 0.70f, 0.76f);
    drawCircle(knobX, y, 9.0f, 0.89f, 0.96f, 0.94f);
    drawCircle(knobX, y, 4.0f, 0.19f, 0.62f, 0.66f);
}

void drawSidebar() {
    constexpr float left = static_cast<float>(kSceneWidth);
    drawRect(left, 0.0f, static_cast<float>(kWindowWidth),
             static_cast<float>(kWindowHeight), 0.035f, 0.075f, 0.12f);
    drawRect(left, 0.0f, left + 3.0f,
             static_cast<float>(kWindowHeight), 0.24f, 0.62f, 0.60f);

    drawText(1020.0f, 660.0f, "WEATHER", GLUT_BITMAP_HELVETICA_18);
    drawText(1020.0f, 638.0f, "CONTROL PANEL");
    drawRect(1018.0f, 623.0f, 1182.0f, 624.0f, 0.42f, 0.60f, 0.63f, 0.65f);

    drawText(1020.0f, 590.0f, "RAINFALL");
    drawText(1020.0f, 565.0f,
             std::to_string(static_cast<int>(gRainLevel)) + " / 500 drops");
    drawSlider(1030.0f, 1170.0f, 526.0f, gRainTarget, 0.0f,
               static_cast<float>(kMaxRaindrops));
    drawText(1020.0f, 503.0f, "DRY");
    drawText(1140.0f, 503.0f, "HEAVY");

    drawText(1020.0f, 465.0f, "WIND DIRECTION");
    drawText(1020.0f, 443.0f,
             std::string(gWindTarget < 0.0f ? "Flow: left  " : "Flow: right  ") +
             std::to_string(static_cast<int>(std::fabs(gWindTarget) /
                                             kMaxWindSpeed * 100.0f)) + "%");
    drawSlider(1030.0f, 1170.0f, 415.0f, gWindTarget,
               -kMaxWindSpeed, kMaxWindSpeed, true);
    drawText(1020.0f, 390.0f, "STRONG LEFT");
    drawText(1102.0f, 390.0f, "STRONG RIGHT");

    drawText(1020.0f, 357.0f, "RAINBOW");
    drawText(1020.0f, 336.0f,
             "Intensity: " +
             std::to_string(static_cast<int>(gRainbowUserVisibility * 100.0f)) + "%");
    drawSlider(1030.0f, 1170.0f, 308.0f, gRainbowUserVisibility, 0.0f, 1.0f);
    drawText(1020.0f, 284.0f, "LOW");
    drawText(1144.0f, 284.0f, "HIGH");

    drawText(1020.0f, 250.0f, "ANIMATION");
    drawControlButton(1020.0f, 205.0f, 1180.0f, 235.0f,
                      gPaused ? "RESUME" : "PAUSE", gPaused);

    drawText(1020.0f, 165.0f, "SCENE");
    drawControlButton(1020.0f, 120.0f, 1180.0f, 150.0f, "RESET SCENE");
    drawText(1020.0f, 61.0f, "Click a control to adjust");
    drawText(1020.0f, 43.0f, "the weather and animation.");
    drawText(1020.0f, 19.0f, "ESC  Exit");
}

void addRipple(float x, float y) {
    for (Ripple& ripple : gRipples) {
        if (!ripple.active) {
            ripple = {x, y, 0.0f, randomFloat(0.55f, 0.90f),
                      randomFloat(3.0f, 6.0f), true};
            return;
        }
    }
    Ripple& ripple = gRipples[static_cast<std::size_t>(
        static_cast<int>(randomFloat(0.0f, static_cast<float>(gRipples.size())))) %
        gRipples.size()];
    ripple = {x, y, 0.0f, randomFloat(0.55f, 0.90f),
              randomFloat(3.0f, 6.0f), true};
}

void initializeParticles() {
    for (Raindrop& drop : gRaindrops) {
        drop = {randomFloat(0.0f, static_cast<float>(kSceneWidth)),
                randomFloat(0.0f, static_cast<float>(kWindowHeight)),
                randomFloat(9.0f, 18.0f), randomFloat(310.0f, 510.0f)};
    }
    for (Ripple& ripple : gRipples) {
        ripple = {0.0f, 0.0f, 0.0f, 0.7f, 0.0f, false};
    }
}

void resetScene() {
    gRainLevel = 340.0f;
    gRainTarget = 340.0f;
    gWind = 70.0f;
    gWindTarget = 70.0f;
    gRainbowUserVisibility = 1.0f;
    gRainbowVisibility = 1.0f;
    gSunVisibility = 0.0f;
    gPaused = false;
    gClouds = {{
        {-60.0f, 545.0f, 1.00f, 13.0f},
        {260.0f, 590.0f, 0.84f, 9.0f},
        {610.0f, 535.0f, 1.12f, 11.0f},
        {960.0f, 600.0f, 0.78f, 7.0f}
    }};
    initializeParticles();
    gLastTime = glutGet(GLUT_ELAPSED_TIME);
}

void updateAnimation(float deltaTime) {
    gRainLevel += (gRainTarget - gRainLevel) * std::min(1.0f, deltaTime * 2.3f);
    gWind += (gWindTarget - gWind) * std::min(1.0f, deltaTime * 5.0f);
    const float clearFactor = clamp01(1.0f - gRainLevel / 500.0f);
    gRainbowVisibility += (clearFactor - gRainbowVisibility) *
                          std::min(1.0f, deltaTime * 0.8f);
    gSunVisibility += (clearFactor - gSunVisibility) *
                      std::min(1.0f, deltaTime * 0.45f);

    for (Cloud& cloud : gClouds) {
        cloud.x += cloud.speed * deltaTime;
        if (cloud.x > 1190.0f) {
            cloud.x = -240.0f;
        }
    }

    const int activeCount = std::max(0, std::min(kMaxRaindrops,
        static_cast<int>(gRainLevel)));
    for (int i = 0; i < activeCount; ++i) {
        Raindrop& drop = gRaindrops[static_cast<std::size_t>(i)];
        drop.x += gWind * deltaTime;
        drop.y -= drop.speed * deltaTime;
        if (drop.y <= kGroundY) {
            if (randomFloat(0.0f, 1.0f) < 0.64f) {
                addRipple(drop.x, kGroundY + randomFloat(0.0f, 4.0f));
            }
            drop.x = randomFloat(-20.0f, static_cast<float>(kSceneWidth + 20));
            drop.y = randomFloat(690.0f, 770.0f);
            drop.length = randomFloat(9.0f, 18.0f);
            drop.speed = randomFloat(310.0f, 510.0f);
        }
        if (drop.x < -25.0f) {
            drop.x = static_cast<float>(kSceneWidth) + 10.0f;
        } else if (drop.x > static_cast<float>(kSceneWidth + 25)) {
            drop.x = -10.0f;
        }
    }

    for (Ripple& ripple : gRipples) {
        if (!ripple.active) {
            continue;
        }
        ripple.age += deltaTime;
        ripple.radius += 24.0f * deltaTime;
        if (ripple.age >= ripple.lifetime) {
            ripple.active = false;
        }
    }
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    drawSky();
    drawSunlight();
    drawRainbow();
    drawHills();

    // The trees frame the house; smaller trees sit farther back.
    drawTree(92.0f, 155.0f, 0.95f);
    drawTree(228.0f, 152.0f, 0.68f);
    drawTree(735.0f, 154.0f, 0.72f);
    drawTree(908.0f, 154.0f, 1.02f);
    drawHouse();
    drawGrassDetails();
    drawClouds();
    drawRain();
    drawPuddles();
    drawHud();
    drawSidebar();

    glutSwapBuffers();
}

void timer(int) {
    const int now = glutGet(GLUT_ELAPSED_TIME);
    float deltaTime = static_cast<float>(now - gLastTime) / 1000.0f;
    gLastTime = now;
    deltaTime = std::min(deltaTime, 0.05f);
    if (!gPaused) {
        updateAnimation(deltaTime);
    }
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void keyboard(unsigned char key, int, int) {
    if (key == 27) {
        std::exit(0);
    }
}

void updateSlidersFromMouse(int x, int y) {
    const float worldX = static_cast<float>(x) *
                         static_cast<float>(kWindowWidth) /
                         static_cast<float>(glutGet(GLUT_WINDOW_WIDTH));
    if (worldX >= 1020.0f && worldX <= 1180.0f) {
        const float sliderX = std::max(1030.0f, std::min(1170.0f, worldX));
        if (gDraggingRainSlider) {
            const float normalized = (sliderX - 1030.0f) / 140.0f;
            gRainTarget = normalized * static_cast<float>(kMaxRaindrops);
        } else if (gDraggingWindSlider) {
            const float normalized = (sliderX - 1030.0f) / 140.0f;
            gWindTarget = (normalized * 2.0f - 1.0f) * kMaxWindSpeed;
        } else if (gDraggingRainbowSlider) {
            gRainbowUserVisibility = (sliderX - 1030.0f) / 140.0f;
        }
    }
}

void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        const float worldX = static_cast<float>(x) *
                             static_cast<float>(kWindowWidth) /
                             static_cast<float>(glutGet(GLUT_WINDOW_WIDTH));
        const float worldY = static_cast<float>(kWindowHeight - y) *
                             static_cast<float>(kWindowHeight) /
                             static_cast<float>(glutGet(GLUT_WINDOW_HEIGHT));
        gDraggingRainSlider = worldX >= 1020.0f && worldX <= 1180.0f &&
                              worldY >= 510.0f && worldY <= 542.0f;
        gDraggingWindSlider = worldX >= 1020.0f && worldX <= 1180.0f &&
                              worldY >= 399.0f && worldY <= 431.0f;
        gDraggingRainbowSlider = worldX >= 1020.0f && worldX <= 1180.0f &&
                                 worldY >= 292.0f && worldY <= 324.0f;
        if (gDraggingRainSlider || gDraggingWindSlider || gDraggingRainbowSlider) {
            updateSlidersFromMouse(x, y);
            glutPostRedisplay();
            return;
        }

        if (worldX < 1020.0f || worldX > 1180.0f) {
            return;
        }
        if (worldY >= 205.0f && worldY <= 235.0f) {
            gPaused = !gPaused;
            gLastTime = glutGet(GLUT_ELAPSED_TIME);
        } else if (worldY >= 120.0f && worldY <= 150.0f) {
            resetScene();
        }
    } else if (button == GLUT_LEFT_BUTTON && state == GLUT_UP) {
        gDraggingRainSlider = false;
        gDraggingWindSlider = false;
        gDraggingRainbowSlider = false;
    }
    glutPostRedisplay();
}

void mouseMotion(int x, int y) {
    if (gDraggingRainSlider || gDraggingWindSlider || gDraggingRainbowSlider) {
        updateSlidersFromMouse(x, y);
        glutPostRedisplay();
    }
}

void reshape(int width, int height) {
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0.0, static_cast<double>(kWindowWidth),
               0.0, static_cast<double>(kWindowHeight));
    glMatrixMode(GL_MODELVIEW);
}

void init() {
    glClearColor(0.16f, 0.28f, 0.43f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glDisable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0.0, static_cast<double>(kWindowWidth),
               0.0, static_cast<double>(kWindowHeight));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    initializeParticles();
}

} // namespace

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(kWindowWidth, kWindowHeight);
    glutInitWindowPosition(80, 60);
    glutCreateWindow("Realistic Rainfall and Rainbow Animation");

    init();
    gLastTime = glutGet(GLUT_ELAPSED_TIME);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouse);
    glutMotionFunc(mouseMotion);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}
