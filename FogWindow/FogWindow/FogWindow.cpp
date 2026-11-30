#include <iostream>
#include <Windows.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <array>

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

constexpr int resolutionScale = 8;

constexpr int cellSize = 32 / resolutionScale;
constexpr int gridHeight = 8 * resolutionScale;
constexpr int gridWidth = 32 * resolutionScale;

const int cellCount = gridWidth * gridHeight;
std::vector<float> velocityX(cellCount, 0.0f);
std::vector<float> velocityY(cellCount, 0.0f);
std::vector<bool> solid(cellCount, false);

using AirCell = std::array<float, 9>;

constexpr int directionX[] = { 0, 1, 0, -1,  0, 1, -1, -1,  1 };
constexpr int directionY[] = { 0, 0, 1,  0, -1, 1,  1, -1, -1 };
constexpr int opposite[]   = { 0, 3, 4,  1,  2, 7,  8,  5,  6 };
constexpr int reflectY[] = { 0, 1, 4, 3, 2, 8, 7, 6, 5 };

constexpr AirCell weights = {
    4.0f / 9.0f,
    1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f,
    1.0f / 36.0f, 1.0f / 36.0f, 1.0f / 36.0f, 1.0f / 36.0f
};

constexpr float inletSpeed = 0.10f;
constexpr float relaxationTime = 0.58f;

std::vector<AirCell> air(cellCount);
std::vector<AirCell> afterCollision(cellCount);
std::vector<AirCell> nextAir(cellCount);

AirCell  equilibrium(float density, float vx, float vy)
{
    AirCell result{};
    const float speedSquared = vx * vx + vy * vy;
    
    for (int d = 0; d < 9; d++)
    {
        const float alongDirection = directionX[d] * vx + directionY[d] * vy;
        result[d] = weights[d] * density *
            (1.0f + 3.0f * alongDirection
                + 4.5f * alongDirection * alongDirection
                - 1.5f * speedSquared);
    }

    return result;
}

void readAir(const AirCell& cell, float& density, float& vx, float& vy)
{
    density = 0.0f;
    vx = 0.0f;
    vy = 0.0f;

    for (int d = 0; d < 9; d++)
    {
        density += cell[d];
        vx += cell[d] * directionX[d];
        vy += cell[d] * directionY[d];
    }

    vx /= density;
    vy /= density;
}

void stepAir()
{
    // Collision: redistribute air within each cell.
    for (int index = 0; index < cellCount; ++index)
    {
        if (solid[index])
        {
            continue;
        }

        float density, vx, vy;

        readAir(air[index], density, vx, vy);
        const AirCell target = equilibrium(density, vx, vy);

        for (int d = 0; d < 9; ++d)
        {
            afterCollision[index][d] = air[index][d]
                + (target[d] - air[index][d]) / relaxationTime;
        }
    }

    // Streaming: each cell pulls incoming air from its neighbors.
    for (int row = 0; row < gridHeight; ++row)
    {
        for (int column = 0; column < gridWidth; ++column)
        {
            const int index = row * gridWidth + column;
            if (solid[index])
            {
                continue;
            }

            for (int d = 0; d < 9; ++d)
            {
                const int sourceRow = row - directionY[d];
                const int sourceColumn = column - directionX[d];

                if (sourceRow < 0 || sourceRow >= gridHeight)
                {
                    nextAir[index][d] = afterCollision[index][reflectY[d]];
                }
                else if (sourceColumn < 0 || sourceColumn >= gridWidth)
                {
                    // The inlet and outlet columns are set below.
                    nextAir[index][d] = afterCollision[index][d];
                }
                else
                {
                    const int source = sourceRow * gridWidth + sourceColumn;
                    nextAir[index][d] = solid[source]
                        ? afterCollision[index][opposite[d]]
                        : afterCollision[source][d];
                }
            }
        }
    }

    const AirCell inlet = equilibrium(1.0f, inletSpeed, 0.0f);
    for (int row = 0; row < gridHeight; ++row)
    {
        const int left = row * gridWidth;
        const int right = left + gridWidth - 1;
        nextAir[left] = inlet;
        nextAir[right] = nextAir[right - 1];
    }
    air.swap(nextAir);
}

int main()
{
    constexpr float cylinderX = 32.0f;
    constexpr float cylinderY = 33.5f;
    constexpr float cylinderRadius = 8.0f;

    for (int row = 0; row < gridHeight; ++row)
    {
        for (int column = 0; column < gridWidth; ++column)
        {
            const int index = row * gridWidth + column;
            const float dx = column - cylinderX;
            const float dy = row - cylinderY;

            solid[index] = dx * dx + dy * dy <= cylinderRadius * cylinderRadius;
            
            // Start with a small upward nudge just behind the cylinder.
            constexpr float nudgeRadius = 5.0f;
            const float nudgeX = dx - (cylinderRadius + 5.0f);
            const float nudgeY = dy - 2.0f;
            const float distanceSquared = nudgeX * nudgeX + nudgeY * nudgeY;

            float initialVy = 0.0f;
            if (!solid[index] && distanceSquared < nudgeRadius * nudgeRadius)
            {
                const float falloff = 1.0f - distanceSquared / (nudgeRadius * nudgeRadius);
                initialVy = -0.02f * falloff;
            }

            air[index] = equilibrium(1.0f, inletSpeed, initialVy);
        }
    }

    const wchar_t fogWindow[] = L"Fog Window";

    WNDCLASSW wc = {};

    wc.lpszClassName = fogWindow;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

    const ATOM registrationResult = RegisterClassW(&wc);

    if (registrationResult == 0)
    {
        std::cout << "Registration failed, error: " << GetLastError() << "\n";
        return 1;
    }

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Fog Window", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
        CW_USEDEFAULT, 1100, 360, nullptr, nullptr, wc.hInstance, nullptr);

    if (hwnd == nullptr)
    {
        std::cout << "Window creation failed, error: " << GetLastError() << "\n";
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);

    MSG message{};
    int result;

    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);

    }

    std::cout << "Message Loop ended.\n";
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }

    if (uMsg == WM_KEYDOWN && wParam == VK_SPACE)
    {
        SetTimer(hwnd, 1, 200 / resolutionScale, nullptr);
        return 0;
    }

    if (uMsg == WM_TIMER && wParam == 1)
    {
        for (int substep = 0; substep < 32; ++substep)
        {
            stepAir();
        }

        for (int index = 0; index < cellCount; ++index)
        {
            if (!solid[index])
            {
                float density;
                readAir(air[index], density, velocityX[index], velocityY[index]);
            }
        }

        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    }

    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT paint{};

        HDC hdc = BeginPaint(hwnd, &paint);

        const int width = gridWidth * cellSize;
        const int height = gridHeight * cellSize;

        HDC bufferDC = CreateCompatibleDC(hdc);
        HBITMAP bufferBitmap = CreateCompatibleBitmap(hdc, width, height);

        if (!bufferDC || !bufferBitmap)
        {
            if (bufferBitmap) DeleteObject(bufferBitmap);
            if (bufferDC) DeleteDC(bufferDC);
            EndPaint(hwnd, &paint);
            return 0;
        }

        HGDIOBJ previousBitmap = SelectObject(bufferDC, bufferBitmap);
        if (!previousBitmap)
        {
            DeleteObject(bufferBitmap);
            DeleteDC(bufferDC);
            EndPaint(hwnd, &paint);
            return 0;
        }

        for (int row = 0; row < gridHeight; row++)
        {
            for (int column = 0; column < gridWidth; column++)
            {
                int top = row * cellSize;
                int left = column * cellSize;
                int right = cellSize + left;
                int bottom = cellSize + top;

                RECT square{ left, top, right, bottom };

                const int index = row * gridWidth + column;

                COLORREF cellColor = RGB(20, 20, 20);

                if (solid[index])
                {
                    cellColor = RGB(65, 110, 160);
                }
                else if (row > 0 && row < gridHeight - 1 &&
                    column > 0 && column < gridWidth - 1)
                {
                    const int left = index - 1;
                    const int right = index + 1;
                    const int above = index - gridWidth;
                    const int below = index + gridWidth;

                    if (!solid[left] && !solid[right] && !solid[above] && !solid[below])
                    {
                        const float verticalChangeAcrossX =
                            (velocityY[right] - velocityY[left]) * 0.5f;
                        const float horizontalChangeAcrossY =
                            (velocityX[below] - velocityX[above]) * 0.5f;

                        const float vorticity = verticalChangeAcrossX - horizontalChangeAcrossY;
                        const float strength = std::clamp(std::abs(vorticity) / 0.03f, 0.0f, 1.0f);
                        const int brightness = static_cast<int>(215.0f * strength);

                        if (vorticity > 0.0f)
                        {
                            cellColor = RGB(20 + brightness, 20 + brightness / 3, 20);
                        }
                        else
                        {
                            cellColor = RGB(20, 20 + brightness / 2, 20 + brightness);
                        }
                    }
                }
                    
                HBRUSH hbrush = CreateSolidBrush(cellColor);

                FillRect(bufferDC, &square, hbrush);

                DeleteObject(hbrush);
            }
        }
        BitBlt(hdc, 0, 0, width, height, bufferDC, 0, 0, SRCCOPY);

        SelectObject(bufferDC, previousBitmap);
        DeleteObject(bufferBitmap);
        DeleteDC(bufferDC);

        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

