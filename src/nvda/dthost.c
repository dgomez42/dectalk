/* dthost.c - 32-bit helper that runs the 32-bit DECtalk.dll for the NVDA add-on.
 * NVDA 2026.1 and later are 64-bit and cannot load a 32-bit DLL, and the 64-bit DECtalk.dll passes buffer
 * addresses to its callback as 32-bit LONGs, so speech to memory does not work there. The add-on therefore
 * starts this program and talks to it over its standard input and output (this also works with 32-bit NVDA).
 * Build (32-bit): cl /nologo /O2 /MT dthost.c user32.lib  (devops/vs2022/dt_nvda.bat does this).
 *
 *   dthost.exe <path of dectalk.dll>
 * Commands on stdin:   'S' <u32 length> <text bytes>   speak (TTS_FORCE)
 *                      'C' <u32 0>                     stop: reset the engine, then answer 'K'
 *                      'Q' <u32 0>                     quit
 * The engine delivers its buffers through window messages of the thread that started it, so the main thread
 * pumps messages and a second thread reads the commands.
 * Frames on stdout:    type byte + u32 little-endian payload length + payload
 *   'R' u32 sample rate (sent once at start), 'A' 16-bit mono PCM, 'I' u32 index mark value (sent at its place
 *   in the audio), 'K' stop done, 'X' start-up failed (payload: text).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { DWORD value, sample, reserved; } IDX;
typedef struct { char *lpData; void *lpPhonemeArray; IDX *lpIndexArray; DWORD maxLen, maxPh, maxIdx, len, nPh, nIdx, reserved; } BUF;
typedef struct { DWORD nLang; void *langs; DWORD rate, minRate, maxRate, nSpeakers, charset, version; } CAPS;
typedef MMRESULT (*pStartupEx)(void **, UINT, DWORD, void (*)(LONG, LONG, DWORD, UINT), LONG);
typedef MMRESULT (*pHandle)(void *);
typedef MMRESULT (*pSpeak)(void *, char *, DWORD);
typedef MMRESULT (*pReset)(void *, BOOL);
typedef MMRESULT (*pOpenMem)(void *, DWORD);
typedef MMRESULT (*pAddBuf)(void *, BUF *);
typedef MMRESULT (*pCaps)(CAPS *);

#define NBUF 4
#define BUFBYTES 4096
#define NIDX 64
static BUF bufs[NBUF]; static char data[NBUF][BUFBYTES]; static IDX idx[NBUF][NIDX];
static void *H; static pAddBuf AddBuffer; static CRITICAL_SECTION outLock; static HANDLE hOut;

static void writeAll(const void *p, DWORD n) { DWORD w; const char *c = p; while (n) { if (!WriteFile(hOut, c, n, &w, NULL) || !w) ExitProcess(0); c += w; n -= w; } }
static void frame(char type, const void *p, DWORD n) { EnterCriticalSection(&outLock); writeAll(&type, 1); writeAll(&n, 4); if (n) writeAll(p, n); LeaveCriticalSection(&outLock); }

static UINT bufferMsg;
static void callback(LONG l1, LONG l2, DWORD param, UINT msg)
{
	BUF *b = (BUF *)l2; DWORD done = 0, i;
	if (!b || msg != bufferMsg) return;
	EnterCriticalSection(&outLock);
	for (i = 0; i < b->nIdx; i++) {	/* audio up to each mark, then the mark */
		DWORD at = b->lpIndexArray[i].sample * 2; if (at > b->len) at = b->len;
		if (at > done) { char t = 'A'; DWORD n = at - done; writeAll(&t, 1); writeAll(&n, 4); writeAll(b->lpData + done, n); done = at; }
		{ char t = 'I'; DWORD n = 4; writeAll(&t, 1); writeAll(&n, 4); writeAll(&b->lpIndexArray[i].value, 4); }
	}
	if (b->len > done) { char t = 'A'; DWORD n = b->len - done; writeAll(&t, 1); writeAll(&n, 4); writeAll(b->lpData + done, n); }
	LeaveCriticalSection(&outLock);
	b->len = 0; b->nIdx = 0; b->nPh = 0;
	AddBuffer(H, b);
}

static int readAll(HANDLE h, void *p, DWORD n) { DWORD r; char *c = p; while (n) { if (!ReadFile(h, c, n, &r, NULL) || !r) return 0; c += r; n -= r; } return 1; }

static pSpeak pSpeakG; static pReset pResetG; static DWORD mainThread; static HANDLE hInG;
static DWORD WINAPI commands(LPVOID unused)
{
	for (;;) {
		char t; DWORD n; char *text;
		if (!readAll(hInG, &t, 1) || !readAll(hInG, &n, 4)) break;
		if (t == 'S') {
			text = (char *)malloc(n + 1); if (!text || !readAll(hInG, text, n)) break; text[n] = 0;
			pSpeakG(H, text, 1 /* TTS_FORCE */); free(text);
		} else if (t == 'C') {
			pResetG(H, FALSE); frame('K', NULL, 0);
		} else break;	/* 'Q', anything unknown, or NVDA gone */
	}
	PostThreadMessageA(mainThread, WM_QUIT, 0, 0);
	return 0;
}

int main(int argc, char **argv)
{
	HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE); hOut = GetStdHandle(STD_OUTPUT_HANDLE);
	InitializeCriticalSection(&outLock);
	bufferMsg = RegisterWindowMessageA("DECtalkBufferMessage");
	if (argc < 2) { frame('X', "usage", 5); return 1; }
	{ char dir[MAX_PATH]; char *s; lstrcpynA(dir, argv[1], MAX_PATH); s = strrchr(dir, '\\'); if (s) { *s = 0; SetCurrentDirectoryA(dir); } }
	HMODULE m = LoadLibraryA(argv[1]);
	if (!m) { frame('X', "LoadLibrary failed", 18); return 1; }
	pStartupEx StartupEx = (pStartupEx)GetProcAddress(m, "TextToSpeechStartupEx");
	pSpeak Speak = (pSpeak)GetProcAddress(m, "TextToSpeechSpeak");
	pReset Reset = (pReset)GetProcAddress(m, "TextToSpeechReset");
	pHandle Shutdown = (pHandle)GetProcAddress(m, "TextToSpeechShutdown");
	pOpenMem OpenMem = (pOpenMem)GetProcAddress(m, "TextToSpeechOpenInMemory");
	pCaps GetCaps = (pCaps)GetProcAddress(m, "TextToSpeechGetCaps");
	AddBuffer = (pAddBuf)GetProcAddress(m, "TextToSpeechAddBuffer");
	if (!StartupEx || !Speak || !Reset || !Shutdown || !OpenMem || !AddBuffer || !GetCaps) { frame('X', "missing export", 14); return 1; }
	if (StartupEx(&H, (UINT)-1, 0x80000000 /* DO_NOT_USE_AUDIO_DEVICE */, callback, 0)) { frame('X', "TextToSpeechStartupEx failed", 28); return 1; }
	if (OpenMem(H, 4 /* WAVE_FORMAT_1M16 */)) { frame('X', "TextToSpeechOpenInMemory failed", 31); return 1; }
	for (int i = 0; i < NBUF; i++) { bufs[i].lpData = data[i]; bufs[i].lpIndexArray = idx[i]; bufs[i].maxLen = BUFBYTES; bufs[i].maxIdx = NIDX; AddBuffer(H, &bufs[i]); }
	{ CAPS c; DWORD rate = 11025; memset(&c, 0, sizeof c); if (!GetCaps(&c) && c.rate) rate = c.rate; frame('R', &rate, 4); }
	pSpeakG = Speak; pResetG = Reset; mainThread = GetCurrentThreadId(); hInG = hIn;
	CreateThread(NULL, 0, commands, NULL, 0, NULL);
	{ MSG msg; while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); } }
	Reset(H, FALSE); Shutdown(H);
	return 0;
}
