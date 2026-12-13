#include <SDL2/SDL.h>
#include <psp2/ctrl.h>
#include <cmath>
#include <vector>

// Schermo PS Vita: 960x544
const int SCREEN_W = 960;
const int SCREEN_H = 544;

struct TireMark {
    float x, y;
    int alpha;
};

struct CarSpec {
    const char* name;
    Uint8 r, g, b;       // Colore carrozzeria
    float power;         // Potenza motore
    float driftGrip;     // Tenuta in derapata
    float turnSpeed;     // Reattività sterzo
};

// Garage JDM: 0 = AE86, 1 = Silvia S13, 2 = Skyline R32, 3 = RX-7 FD
CarSpec garage[4] = {
    {"Toyota AE86 Trueno", 240, 240, 240, 520.0f, 0.94f, 3.4f},
    {"Nissan Silvia S13",  45,  140, 110, 620.0f, 0.92f, 3.6f},
    {"Nissan Skyline R32", 70,  75,  85,  720.0f, 0.95f, 3.2f},
    {"Mazda RX-7 FD3S",    220, 45,  45,  680.0f, 0.91f, 3.8f}
};

void drawRotatedCar(SDL_Renderer* renderer, float cx, float cy, float angle, CarSpec spec) {
    // Disegna il corpo vettoriale stile JDM (44x22 px)
    float w = 44.0f;
    float h = 22.0f;
    float cosA = cosf(angle);
    float sinA = sinf(angle);

    auto rotX = [&](float lx, float ly) { return cx + lx * cosA - ly * sinA; };
    auto rotY = [&](float lx, float ly) { return cy + lx * sinA + ly * cosA; };

    // Punti scocca
    SDL_Point body[5] = {
        {(int)rotX(-w/2, -h/2), (int)rotY(-w/2, -h/2)},
        {(int)rotX( w/2, -h/2), (int)rotY( w/2, -h/2)},
        {(int)rotX( w/2,  h/2), (int)rotY( w/2,  h/2)},
        {(int)rotX(-w/2,  h/2), (int)rotY(-w/2,  h/2)},
        {(int)rotX(-w/2, -h/2), (int)rotY(-w/2, -h/2)}
    };

    // Riempimento semplice tramite linee orizzontali ruotate
    SDL_SetRenderDrawColor(renderer, spec.r, spec.g, spec.b, 255);
    for (float ly = -h/2; ly <= h/2; ly += 1.0f) {
        SDL_RenderDrawLine(renderer,
            (int)rotX(-w/2, ly), (int)rotY(-w/2, ly),
            (int)rotX( w/2, ly), (int)rotY( w/2, ly));
    }

    // Parabrezza e lunotto scuri
    SDL_SetRenderDrawColor(renderer, 25, 30, 35, 255);
    for (float ly = -h/2 + 3; ly <= h/2 - 3; ly += 1.0f) {
        SDL_RenderDrawLine(renderer,
            (int)rotX(2, ly), (int)rotY(2, ly),
            (int)rotX(10, ly), (int)rotY(10, ly));
        SDL_RenderDrawLine(renderer,
            (int)rotX(-14, ly), (int)rotY(-14, ly),
            (int)rotX(-8, ly), (int)rotY(-8, ly));
    }

    // Alettone posteriore JDM
    SDL_SetRenderDrawColor(renderer, 15, 15, 15, 255);
    for (float ly = -h/2 - 1; ly <= h/2 + 1; ly += 1.0f) {
        SDL_RenderDrawLine(renderer,
            (int)rotX(-w/2 - 2, ly), (int)rotY(-w/2 - 2, ly),
            (int)rotX(-w/2 + 2, ly), (int)rotY(-w/2 + 2, ly));
    }

    // Contorno
    SDL_SetRenderDrawColor(renderer, 10, 10, 10, 255);
    SDL_RenderDrawLines(renderer, body, 5);
}

int main(int argc, char* argv[]) {
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("FRL JDM", 0, 0, SCREEN_W, SCREEN_H, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    SceCtrlData pad;

    int selectedCar = 0;
    bool inGarage = true;
    uint32_t oldButtons = 0;

    // Stato fisica auto
    float carX = 0.0f, carY = 0.0f;
    float velX = 0.0f, velY = 0.0f;
    float angle = 0.0f;
    float angularVel = 0.0f;
    float driftScore = 0.0f;

    std::vector<TireMark> marks;
    Uint32 lastTick = SDL_GetTicks();

    while (true) {
        Uint32 now = SDL_GetTicks();
        float dt = (now - lastTick) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        lastTick = now;

        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~oldButtons;
        oldButtons = pad.buttons;

        if (inGarage) {
            if (pressed & SCE_CTRL_RIGHT) selectedCar = (selectedCar + 1) % 4;
            if (pressed & SCE_CTRL_LEFT)  selectedCar = (selectedCar + 3) % 4;
            if (pressed & SCE_CTRL_CROSS) {
                inGarage = false;
                carX = 0.0f; carY = -320.0f;
                velX = 0.0f; velY = 0.0f;
                angle = 0.0f; driftScore = 0.0f;
                marks.clear();
            }

            // Render Garage
            SDL_SetRenderDrawColor(renderer, 30, 34, 40, 255);
            SDL_RenderClear(renderer);

            // Pedana garage
            SDL_Rect padRect = {SCREEN_W/2 - 140, SCREEN_H/2 - 90, 280, 180};
            SDL_SetRenderDrawColor(renderer, 50, 55, 65, 255);
            SDL_RenderFillRect(renderer, &padRect);

            // Indicatori auto (4 box in basso per capire quale JDM è selezionata)
            for (int i = 0; i < 4; i++) {
                SDL_Rect slot = {SCREEN_W/2 - 180 + i * 95, SCREEN_H - 90, 75, 45};
                SDL_SetRenderDrawColor(renderer, garage[i].r, garage[i].g, garage[i].b, 255);
                SDL_RenderFillRect(renderer, &slot);
                if (i == selectedCar) {
                    SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
                    SDL_RenderDrawRect(renderer, &slot);
                }
            }

            drawRotatedCar(renderer, SCREEN_W / 2.0f, SCREEN_H / 2.0f, now * 0.0015f, garage[selectedCar]);
            SDL_RenderPresent(renderer);
            continue;
        }

        // Torna al garage con SELECT
        if (pressed & SCE_CTRL_SELECT) {
            inGarage = true;
            continue;
        }

        CarSpec car = garage[selectedCar];

        // Input analogico + croce direzionale
        float steer = 0.0f;
        if (pad.buttons & SCE_CTRL_LEFT)  steer -= 1.0f;
        if (pad.buttons & SCE_CTRL_RIGHT) steer += 1.0f;
        float lx = (pad.lx - 128) / 128.0f;
        if (fabsf(lx) > 0.18f) steer = lx;

        bool gas = (pad.buttons & SCE_CTRL_CROSS) || (pad.buttons & SCE_CTRL_RTRIGGER);
        bool brake = (pad.buttons & SCE_CTRL_LTRIGGER);
        bool handbrake = (pad.buttons & SCE_CTRL_SQUARE) || (pad.buttons & SCE_CTRL_CIRCLE);

        float forwardX = cosf(angle);
        float forwardY = sinf(angle);
        float rightX = -sinf(angle);
        float rightY = cosf(angle);

        // Accelerazione e freno
        if (gas) {
            velX += forwardX * car.power * dt;
            velY += forwardY * car.power * dt;
        }
        if (brake) {
            velX -= forwardX * (car.power * 0.7f) * dt;
            velY -= forwardY * (car.power * 0.7f) * dt;
        }

        // Scomposizione velocità (avanti vs laterale per fisica drift)
        float forwardSpeed = velX * forwardX + velY * forwardY;
        float lateralSpeed = velX * rightX + velY * rightY;

        // Sterzo + kick del freno a mano
        float steerEffect = steer * car.turnSpeed * (handbrake ? 1.45f : 1.0f);
        if (fabsf(forwardSpeed) > 15.0f || handbrake) {
            angularVel += (steerEffect * (forwardSpeed >= -5.0f ? 1.0f : -1.0f) - angularVel) * 10.0f * dt;
        } else {
            angularVel *= 0.85f;
        }
        angle += angularVel * dt;

        // Attrito laterale ridotto durante freno a mano = derapata fluida
        float grip = handbrake ? 0.985f : car.driftGrip;
        lateralSpeed *= powf(grip, dt * 60.0f);
        forwardSpeed *= powf(0.985f, dt * 60.0f);

        velX = forwardX * forwardSpeed + rightX * lateralSpeed;
        velY = forwardY * forwardSpeed + rightY * lateralSpeed;

        carX += velX * dt;
        carY += velY * dt;

        // Calcolo punti drift e scie pneumatici
        bool isDrifting = fabsf(lateralSpeed) > 65.0f && fabsf(forwardSpeed) > 80.0f;
        if (isDrifting) {
            driftScore += fabsf(lateralSpeed) * dt * 0.5f;
            float rx = carX - forwardX * 18.0f;
            float ry = carY - forwardY * 18.0f;
            marks.push_back({rx + rightX * 9.0f, ry + rightY * 9.0f, 180});
            marks.push_back({rx - rightX * 9.0f, ry - rightY * 9.0f, 180});
            if (marks.size() > 600) marks.erase(marks.begin(), marks.begin() + 2);
        }

        // Telecamera centrata sull'auto
        float camX = carX - SCREEN_W / 2.0f;
        float camY = carY - SCREEN_H / 2.0f;

        // Sfondo erba / esterno pista
        SDL_SetRenderDrawColor(renderer, 55, 110, 55, 255);
        SDL_RenderClear(renderer);

        // Circuito ovale / touge con rettilinei larghi per drift
        SDL_SetRenderDrawColor(renderer, 65, 68, 74, 255);
        for (int a = 0; a < 360; a += 2) {
            float rad = a * 3.14159f / 180.0f;
            float tx = cosf(rad) * 650.0f;
            float ty = sinf(rad) * 340.0f;
            SDL_Rect roadPatch = {(int)(tx - 110 - camX), (int)(ty - 110 - camY), 220, 220};
            SDL_RenderFillRect(renderer, &roadPatch);
        }

        // Disegna scie gomme
        for (auto& m : marks) {
            SDL_SetRenderDrawColor(renderer, 20, 20, 20, m.alpha);
            SDL_Rect r = {(int)(m.x - camX - 2), (int)(m.y - camY - 2), 4, 4};
            SDL_RenderFillRect(renderer, &r);
        }

        // Disegna auto JDM al centro
        drawRotatedCar(renderer, SCREEN_W / 2.0f, SCREEN_H / 2.0f, angle, car);

        // Barra punteggio drift in alto
        int barW = (int)(driftScore * 0.2f);
        if (barW > 400) barW = 400;
        SDL_Rect scoreBg = {20, 20, 404, 18};
        SDL_SetRenderDrawColor(renderer, 20, 20, 20, 255);
        SDL_RenderFillRect(renderer, &scoreBg);
        SDL_Rect scoreBar = {22, 22, barW, 14};
        SDL_SetRenderDrawColor(renderer, isDrifting ? 255 : 0, isDrifting ? 140 : 210, 0, 255);
        SDL_RenderFillRect(renderer, &scoreBar);

        SDL_RenderPresent(renderer);
    }

    return 0;
}
