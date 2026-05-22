// TextCraft.cpp : Win32 Application with Rich Edit Control
//

#include <windows.h>
#include <richedit.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "Core/Scene.h"
#include "WaveOut.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")

#define DEBUG_INFO_LEN 1024
#define ID_TIMER 1
#define ID_RICHEDIT 101

// Window dimensions
#define CHAR_WIDTH 20
#define CHAR_HEIGHT 40
#define SCENE_WIDTH 75
#define SCENE_HEIGHT 22
#define WINDOW_WIDTH (SCENE_WIDTH * CHAR_WIDTH + 16)
#define WINDOW_HEIGHT (SCENE_HEIGHT * CHAR_HEIGHT + 40)

// Static buffers to avoid frequent malloc/free
#define MAX_TEXT_BUFFER_SIZE (SCENE_WIDTH * SCENE_HEIGHT + SCENE_HEIGHT + 1)
#define MAX_WIDE_BUFFER_SIZE (MAX_TEXT_BUFFER_SIZE * 2)

static char g_textBuffer[MAX_TEXT_BUFFER_SIZE];
static WCHAR g_wideBuffer[MAX_WIDE_BUFFER_SIZE];
static DWORD g_colorCache[256]; // Cache for color lookup

// Global variables
HWND g_hWnd = NULL;
HWND g_hRichEdit = NULL;
HFONT g_hFont = NULL;
WaveOut* g_pWaveOut = NULL;
WNDPROC g_origRichEditProc = NULL; // Original RichEdit window procedure
bool g_bCursorHidden = false; // Track cursor visibility state

int planex = 5;
int planey = 5;
int planef = 0;
int mousebutton = 0;
int runtime = 0;
int button = 0;
char debugInfo[DEBUG_INFO_LEN] = "hehe\n";

int g_width = SCENE_WIDTH;
int g_height = SCENE_HEIGHT;
int g_depth = 10;
int g_colorCount = 0;
RichTextColor* g_colorTable = NULL;
void* g_dataBuffer = NULL;

// Forward declarations
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK RichEditSubclassProc(HWND, UINT, WPARAM, LPARAM);
void InitRichEdit(HWND hWndParent);
void UpdateDisplay(RichTextChar* output);
void RenderToRichEdit(RichTextChar* output);
DWORD RGBToColorRef(RichTextColor* color);
void ErrorExit(LPSTR lpszMessage);
void BuildColorCache();

// WinMain entry point
int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // Load Rich Edit library
    HMODULE hRichEdit = LoadLibrary(TEXT("Msftedit.dll"));
    if (!hRichEdit) {
        hRichEdit = LoadLibrary(TEXT("Riched20.dll"));
    }
    if (!hRichEdit) {
        MessageBox(NULL, TEXT("Failed to load Rich Edit library"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return 1;
    }

    // Register window class
    WNDCLASSEX wcex = {0};
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wcex.lpszMenuName = NULL;
    wcex.lpszClassName = TEXT("TextCraftClass");
    wcex.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassEx(&wcex)) {
        MessageBox(NULL, TEXT("Call to RegisterClassEx failed!"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return 1;
    }

    // Calculate window size
    RECT rc = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    // Create window
    g_hWnd = CreateWindow(
        TEXT("TextCraftClass"),
        TEXT("TextCraft"),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hInstance, NULL);

    if (!g_hWnd) {
        MessageBox(NULL, TEXT("Call to CreateWindow failed!"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return 1;
    }

    // Initialize Rich Edit control
    InitRichEdit(g_hWnd);

    // Load game data
    FILE* fp;
    fopen_s(&fp, "Data.bin", "rb");
    if (!fp) {
        MessageBox(NULL, TEXT("Failed to load Data.bin"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return 1;
    }
    fseek(fp, 0, SEEK_END);
    int fileLength = ftell(fp);
    g_dataBuffer = malloc(fileLength);
    fseek(fp, 0, SEEK_SET);
    fread(g_dataBuffer, 1, fileLength, fp);
    fclose(fp);

    // Initialize scene
    initScene(g_dataBuffer, timeGetTime(), g_width, g_height, g_depth, &g_colorTable, &g_colorCount);
    
    // Build color cache after scene initialization
    BuildColorCache();

    // Initialize WaveOut audio (8-bit, mono, 44100Hz)
    WAVEFORMATEX waveFormat = {0};
    waveFormat.wFormatTag = WAVE_FORMAT_PCM;
    waveFormat.nChannels = 1;
    waveFormat.nSamplesPerSec = 44100;
    waveFormat.nAvgBytesPerSec = 44100;
    waveFormat.nBlockAlign = 1;
    waveFormat.wBitsPerSample = 8;
    waveFormat.cbSize = 0;

    g_pWaveOut = new WaveOut(&waveFormat, 100, 8);
    if (!g_pWaveOut->Start()) {
        MessageBox(NULL, TEXT("WaveOut::Start failed"), TEXT("Error"), MB_OK | MB_ICONERROR);
        return 1;
    }

    // Set up timer for game loop (approximately 100 FPS, every 10ms)
    SetTimer(g_hWnd, ID_TIMER, 10, NULL);

    // Show and update window
    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    // Main message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Cleanup
    if (g_pWaveOut) {
        g_pWaveOut->Stop();
        delete g_pWaveOut;
        g_pWaveOut = NULL;
    }
    if (g_hFont) {
        DeleteObject(g_hFont);
    }
    if (g_dataBuffer) {
        free(g_dataBuffer);
    }
    if (hRichEdit) {
        FreeLibrary(hRichEdit);
    }

    return (int)msg.wParam;
}

// Initialize Rich Edit control
void InitRichEdit(HWND hWndParent)
{
    // Create Rich Edit control
    g_hRichEdit = CreateWindowEx(
        0,
        MSFTEDIT_CLASS,
        TEXT(""),
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY,
        0, 0, WINDOW_WIDTH, WINDOW_HEIGHT,
        hWndParent,
        (HMENU)ID_RICHEDIT,
        (HINSTANCE)GetWindowLongPtr(hWndParent, GWLP_HINSTANCE),
        NULL);

    if (!g_hRichEdit) {
        ErrorExit("Failed to create Rich Edit control");
    }

    // Create monospace font (Consolas)
    g_hFont = CreateFont(
        CHAR_HEIGHT,             // Height
        CHAR_WIDTH,              // Width
        0, 0,                    // Escapement, Orientation
        FW_NORMAL,               // Weight
        FALSE, FALSE, FALSE,     // Italic, Underline, StrikeOut
        DEFAULT_CHARSET,         // CharSet
        OUT_DEFAULT_PRECIS,      // OutputPrecision
        CLIP_DEFAULT_PRECIS,     // ClipPrecision
        DEFAULT_QUALITY,         // Quality
        FIXED_PITCH | FF_DONTCARE, // PitchAndFamily
        TEXT("Consolas"));       // FaceName

    if (!g_hFont) {
        // Fallback to system monospace font
        g_hFont = CreateFont(
            CHAR_HEIGHT, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, FIXED_PITCH | FF_DONTCARE, TEXT("Courier New"));
    }

    // Set font
    SendMessage(g_hRichEdit, WM_SETFONT, (WPARAM)g_hFont, TRUE);

    // Set background color to black
    SendMessage(g_hRichEdit, EM_SETBKGNDCOLOR, 0, RGB(0, 0, 0));

    // Disable word wrap
    SendMessage(g_hRichEdit, EM_SETTARGETDEVICE, (WPARAM)0, (LPARAM)TRUE);
    
    // Set to read-only (already in style, but enforce it)
    SendMessage(g_hRichEdit, EM_SETREADONLY, TRUE, 0);
    
    // Hide the caret
    HideCaret(g_hRichEdit);
    
    // Disable selection highlighting - use compatible method
    // Set selection color to match background (black)
    CHARFORMAT2 cf;
    cf.cbSize = sizeof(CHARFORMAT2);
    cf.dwMask = CFM_BACKCOLOR;
    cf.crBackColor = RGB(0, 0, 0); // Black background
    SendMessage(g_hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    
    // Subclass RichEdit to capture mouse messages
    g_origRichEditProc = (WNDPROC)SetWindowLongPtr(g_hRichEdit, GWLP_WNDPROC, (LONG_PTR)RichEditSubclassProc);
}

// Subclass procedure for RichEdit to forward mouse messages to parent
LRESULT CALLBACK RichEditSubclassProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        // Forward mouse messages to parent window
        SendMessage(GetParent(hWnd), message, wParam, lParam);
        // Prevent RichEdit from processing mouse clicks (no selection, no cursor movement)
        return 0;
    
    case WM_SETCURSOR:
        // Hide cursor when over RichEdit
        if (!g_bCursorHidden) {
            ShowCursor(FALSE);
            g_bCursorHidden = true;
        }
        return TRUE; // We handled it
    
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
        // Ignore keyboard input to prevent cursor movement
        return 0;
    }
    
    // Call original procedure
    return CallWindowProc(g_origRichEditProc, hWnd, message, wParam, lParam);
}

// Build color lookup cache
void BuildColorCache()
{
    if (!g_colorTable || g_colorCount <= 0) return;
    
    for (int i = 0; i < 256 && i < g_colorCount; i++)
    {
        RichTextColor* c = &g_colorTable[i];
        g_colorCache[i] = RGB(c->r, c->g, c->b);
    }
}

// Window procedure
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    static DWORD lastTick = 0;

    switch (message)
    {
    case WM_TIMER:
        if (wParam == ID_TIMER)
        {
            DWORD curTick = timeGetTime();
            if (curTick - lastTick >= 10)
            {
                uint8_t pcm[1024 * 4];
                int pcmLen = sizeof(pcm);
                int state;
                
                RichTextChar* output = updateScene(curTick, planex, planey, planef, pcm, &pcmLen, &button, &state);
                planef = 0;
                
                if (button == 1)
                {
                    restartScene(curTick);
                }

                runtime = timeGetTime() - lastTick;
                lastTick = curTick;

                // Play audio
                if (pcmLen > 0 && g_pWaveOut != NULL) {
                    g_pWaveOut->PlayAudio((char*)pcm, pcmLen);
                }

                // Update display
                UpdateDisplay(output);
            }
        }
        break;

    case WM_MOUSEMOVE:
        {
            POINT pt;
            pt.x = LOWORD(lParam);
            pt.y = HIWORD(lParam);
            
            // Convert screen coordinates to character coordinates
            int charX = pt.x / CHAR_WIDTH;
            int charY = pt.y / CHAR_HEIGHT;
            
            if (charX >= 0 && charX < g_width && charY >= 0 && charY < g_height)
            {
                planex = charX;
                planey = charY;
                planef |= touchMove;
                
                if (!mousebutton)
                {
                    planef &= ~touchUp;
                }
                
                sprintf(debugInfo, "mouse moved: %d, %d, runtime %d ms\n", planex, planey, runtime);
            }
        }
        break;

    case WM_LBUTTONDOWN:
        planef |= touchDown;
        mousebutton = 1;
        strcpy(debugInfo, "button press\n");
        SetCapture(hWnd);
        break;

    case WM_LBUTTONUP:
        if (mousebutton)
        {
            planef |= touchUp;
            mousebutton = 0;
            strcpy(debugInfo, "button release\n");
        }
        ReleaseCapture();
        break;

    case WM_KEYDOWN:
        sprintf(debugInfo, "Key event: key pressed\n");
        break;

    case WM_KEYUP:
        sprintf(debugInfo, "Key event: key released\n");
        break;

    case WM_SETCURSOR:
        // Show cursor when not over RichEdit (i.e., over parent window areas)
        if (g_bCursorHidden) {
            ShowCursor(TRUE);
            g_bCursorHidden = false;
        }
        return DefWindowProc(hWnd, message, wParam, lParam);

    case WM_CLOSE:
        DestroyWindow(hWnd);
        break;

    case WM_DESTROY:
        KillTimer(hWnd, ID_TIMER);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// Convert RichTextColor to COLORREF
DWORD RGBToColorRef(RichTextColor* color)
{
    return RGB(color->r, color->g, color->b);
}

// Map color index to console-like color attributes
// Returns a COLORREF for the given color index
DWORD GetColorFromIndex(int colorIndex, RichTextColor* colorTable, int colorCount)
{
    if (colorIndex < 0 || colorIndex >= colorCount)
    {
        return RGB(128, 128, 128); // Default gray
    }
    
    RichTextColor* color = &colorTable[colorIndex];
    return RGB(color->r, color->g, color->b);
}

// Update the Rich Edit display
void UpdateDisplay(RichTextChar* output)
{
    if (!g_hRichEdit || !output) return;
    
    RenderToRichEdit(output);
}

// Render text to Rich Edit control with colors
void RenderToRichEdit(RichTextChar* output)
{
    if (!g_hRichEdit || !output || !g_colorTable) return;

    // Use static buffers - no malloc/free needed
    
    // Build wide string content directly, handling extended ASCII (values 128-255)
    // RichEdit expects Unicode, so we need to properly convert extended ASCII
    int textPos = 0;
    for (int y = 0; y < g_height; y++)
    {
        for (int x = 0; x < g_width; x++)
        {
            RichTextChar* ch = &output[y * g_width + x];
            unsigned char c = ch->c;
            
            // Handle extended ASCII characters (128-255)
            // Map them to their Unicode equivalents in the Latin-1 Supplement block
            if (c < 128) {
                // Standard ASCII - direct copy
                g_wideBuffer[textPos++] = (WCHAR)c;
            } else {
                // Extended ASCII (128-255) maps directly to Unicode U+0080 to U+00FF
                // This covers characters like ¯ (175 = 0xAF = U+00AF)
                g_wideBuffer[textPos++] = (WCHAR)c;  // Unicode codepoint same as extended ASCII
            }
        }
        g_wideBuffer[textPos++] = L'\n';
    }
    g_wideBuffer[textPos] = L'\0';

    // Set text
    SetWindowText(g_hRichEdit, g_wideBuffer);
    
    // Apply color formatting using cached colors
    CHARRANGE cr;
    CHARFORMAT2 cf;
    cf.cbSize = sizeof(CHARFORMAT2);
    cf.dwMask = CFM_COLOR;
    cf.dwEffects = 0;
    
    // Process each character with its color - optimized to batch same-color runs
    int charIndex = 0;
    int startRun = 0;
    int lastColorIndex = -1;
    
    for (int y = 0; y < g_height; y++)
    {
        for (int x = 0; x < g_width; x++)
        {
            RichTextChar* ch = &output[y * g_width + x];
            int colorIdx = ch->i;
            
            // Check if color changed
            if (colorIdx != lastColorIndex)
            {
                // Apply color to previous run
                if (charIndex > startRun && lastColorIndex >= 0)
                {
                    cr.cpMin = startRun;
                    cr.cpMax = charIndex;
                    SendMessage(g_hRichEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                    
                    // Use cached color
                    cf.crTextColor = (lastColorIndex < 256) ? g_colorCache[lastColorIndex] : RGB(128, 128, 128);
                    SendMessage(g_hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
                }
                
                startRun = charIndex;
                lastColorIndex = colorIdx;
            }
            
            charIndex++;
        }
        charIndex++; // For newline
    }
    
    // Apply color to last run
    if (charIndex > startRun && lastColorIndex >= 0)
    {
        cr.cpMin = startRun;
        cr.cpMax = charIndex;
        SendMessage(g_hRichEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
        
        cf.crTextColor = (lastColorIndex < 256) ? g_colorCache[lastColorIndex] : RGB(128, 128, 128);
        SendMessage(g_hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    }
    
    // Reset selection
    cr.cpMin = 0;
    cr.cpMax = 0;
    SendMessage(g_hRichEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
}

void ErrorExit(LPSTR lpszMessage)
{
    char buf[512];
    sprintf(buf, "%s\n", lpszMessage);
    MessageBoxA(NULL, buf, "Error", MB_OK | MB_ICONERROR);
    
    if (g_pWaveOut != NULL) {
        g_pWaveOut->Stop();
        delete g_pWaveOut;
        g_pWaveOut = NULL;
    }
    
    ExitProcess(0);
}
