#include <iostream>
#include <Windows.h>
#include <vector>
#include <cmath>
#include <algorithm>

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

constexpr int resolutionScale = 8;

constexpr int cellSize = 32 / resolutionScale;
constexpr int gridHeight = 8 * resolutionScale;
constexpr int gridWidth = 16 * resolutionScale;

const int cellCount = gridWidth * gridHeight;
std::vector<float> fog(cellCount, 0.0f);
std::vector<float> velocityX(cellCount, 0.0f);
std::vector<float> velocityY(cellCount, 0.0f);
std::vector<bool> solid(cellCount, false);

int main()
{
    for (int row = 0; row < gridHeight; ++row)
    {
        for (int column = 0; column < gridWidth; ++column)
        {
            const int index = row * gridWidth + column;
            const int layoutRow = row / resolutionScale;
            const int layoutColumn = column / resolutionScale;

            solid[index] = layoutColumn == 5 &&
                (layoutRow == 5 || layoutRow == 6);

            const float rowCenter = (row + 0.5f) / resolutionScale;
            const float flowBlend = std::clamp((rowCenter - 3.0f) / 2.0f, 0.0f, 1.0f);
            velocityX[index] = 0.5f * flowBlend * flowBlend * (3.0f - 2.0f * flowBlend);

            const float columnCenter = (column + 0.5f) / resolutionScale;

            if (layoutRow == 4 && columnCenter >= 4.25f && columnCenter < 5.0f)
            {
                const float turn = (columnCenter - 4.25f) / (5.0f - 4.25f);
                velocityY[index] = -0.5f * turn * turn * (3.0f - 2.0f * turn);
            }
            else if ((layoutRow == 6 || layoutRow == 7) && layoutColumn == 4)
            {
                velocityY[index] = 0.5f;
            }
            else if (layoutColumn >= 7 && layoutRow == 5)
            {
                velocityY[index] = 0.2f;
            }
            else if (layoutColumn >= 7 && layoutRow == 6)
            {
                velocityY[index] = -0.2f;
            }

            // Measure from the center of the vortex in the original layout's units.
            const float offsetX = (column + 0.5f) / resolutionScale - 9.0f;
            const float OffsetY = (row + 0.5f) / resolutionScale - 5.5f;
            constexpr float radius = 2.5f;
            const float distance = std::sqrt(offsetX * offsetX + OffsetY * OffsetY);

            if (distance < radius)
            {
                const float blend = 1.0f - distance / radius;
                const float swirlX = -0.9f * OffsetY / radius;
                const float swirlY = 0.9f * offsetX / radius;

                velocityX[index] = velocityX[index] * (1.0f - blend) + swirlX * blend;
                velocityY[index] = velocityY[index] * (1.0f - blend) + swirlY * blend;
            }
        }
    }

    for (int pass = 0; pass < 8; ++pass)
    {
        std::vector<float> smoothedX = velocityX;
        std::vector<float> smoothedY = velocityY;

        for (int row = 1; row < gridHeight - 1; ++row)
        {
            for (int column = 1; column < gridWidth - 1; ++column)
            {
                const int index = row * gridWidth + column;

                if (solid[index])
                {
                    continue;
                }

                float sumX = 4.0f * velocityX[index];
                float sumY = 4.0f * velocityY[index];
                float totalWeight = 4.0f;
                const int neighbors[] = {
                    index - 1, index + 1, index - gridWidth, index + gridWidth
                };

                for (int neighbor : neighbors)
                {
                    if (!solid[neighbor])
                    {
                        sumX += velocityX[neighbor];
                        sumY += velocityY[neighbor];
                        totalWeight += 1.0f;
                    }
                }

                smoothedX[index] = sumX / totalWeight;
                smoothedY[index] = sumY / totalWeight;
            }
        }
        
        velocityX.swap(smoothedX);
        velocityY.swap(smoothedY);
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
        CW_USEDEFAULT, 640, 480, nullptr, nullptr, wc.hInstance, nullptr);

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
        std::vector<float> nextFog = fog;
        std::vector<float> horizontalFog = nextFog;

        static int tickInCycle = 0;
       /* constexpr int pulseLength = 8 * resolutionScale;*/
        constexpr int cycleLength = 32 * resolutionScale;

        //const bool inletOn = tickInCycle < pulseLength;

        for (int row = 0; row < gridHeight; row++)
        {
            for (int column = 0; column < gridWidth; column++)
            {
                const int index = row * gridWidth + column;

                if (solid[index])
                {
                    horizontalFog[index] = 0.0f;
                    continue;
                }

                if (column == 0)
                {
                    const float phase = 6.2831853f * tickInCycle / cycleLength;
                    const float acrossInlet =
                        (static_cast<float>(row % resolutionScale) + 0.5f) / resolutionScale;
                    
                    const float edgeFade = std::sin(3.14159265f * acrossInlet);

                    const float inletDensity =
                        0.55f
                        + 0.25f * std::sin(3.0f * phase + 4.0f * acrossInlet)
                        + 0.15f * std::sin(5.0f * phase - 6.0f * acrossInlet);

                    horizontalFog[index] =
                        (row / resolutionScale == 5) ? inletDensity * edgeFade : 0.0f;
                }
                else
                {
                    const float speed = velocityX[index];
                    const int sourceColumn = column + (speed < 0.0f ? 1 : -1);
                    const float weight = speed < 0.0f ? -speed : speed;

                    float sourceDensity = 0.0f;
                    if (sourceColumn >= 0 && sourceColumn < gridWidth)
                    {
                        const int sourceIndex = row * gridWidth + sourceColumn;
                        if (!solid[sourceIndex])
                        {
                            sourceDensity = fog[sourceIndex];
                        }
                    }

                    horizontalFog[index] =
                        fog[index] * (1.0f - weight) + sourceDensity * weight;
                }
            }
        }
    

        for (int row = 0; row < gridHeight; row++)
        {
            for (int column = 0; column < gridWidth; column++)
            {
                const int index = row * gridWidth + column;

                if (solid[index])
                {
                    nextFog[index] = 0.0f;
                    continue;
                }

                const float verticalSpeed = velocityY[index];
                const int sourceRow = row + (verticalSpeed < 0.0f ? 1 : -1);
                const float weight = verticalSpeed < 0.0f ? -verticalSpeed : verticalSpeed;

                float sourceDensity = 0.0f;
                if (sourceRow >= 0 && sourceRow < gridHeight)
                {
                    const int sourceIndex = sourceRow * gridWidth + column;
                    if (!solid[sourceIndex])
                    {
                        sourceDensity = horizontalFog[sourceIndex];
                    }
                }

                nextFog[index] =
                    horizontalFog[index] * (1.0f - weight) + sourceDensity * weight;
            }
        }
        fog = nextFog;
        tickInCycle = (tickInCycle + 1) % cycleLength;
        InvalidateRect(hwnd, nullptr, FALSE);

        return 0;
    }

    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT paint{};

        HDC hdc = BeginPaint(hwnd, &paint);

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

                const float density = fog[index];

                const int shade = static_cast<int>(std::sqrt(density) * 190.0f);
                COLORREF cellColor = RGB(shade, shade, shade);

                if (solid[index])
                {
                    cellColor = RGB(65, 110, 160);
                }
                    
                HBRUSH hbrush = CreateSolidBrush(cellColor);

                FillRect(hdc, &square, hbrush);

                DeleteObject(hbrush);
            }
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

