#pragma once
#include <windows.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define QILLQAY_ABI_VERSION 1
enum QillqayEvent {Q_DOCUMENT=1,Q_CHANGE=2,Q_SAVED=3,Q_LANGUAGE=4,Q_CLOSING=5};
typedef struct QillqayHost {
    uint32_t version;
    uint32_t size;
    HWND window,editor,preview;
    // UI thread only. Offsets are UTF-16 units in the original LF Markdown.
    // Passing a null buffer returns required space including the trailing NUL.
    uint32_t (WINAPI *read)(wchar_t* buffer,uint32_t capacity);
    void (WINAPI *selection)(uint32_t* start,uint32_t* end);
    BOOL (WINAPI *replace)(uint32_t start,uint32_t end,const wchar_t* text);
    const wchar_t* (WINAPI *language)(void);
    const wchar_t* (WINAPI *path)(void);
} QillqayHost;
typedef struct QillqayPlugin {
    uint32_t version;
    uint32_t size;
    const wchar_t* name;
    uint32_t commands;
    const wchar_t* (WINAPI *label)(uint32_t index);
    void (WINAPI *invoke)(uint32_t index);
    void (WINAPI *event)(uint32_t eventId);
} QillqayPlugin;
typedef const QillqayPlugin* (WINAPI *QillqayInit)(const QillqayHost* host);
#ifdef QILLQAY_EXPORT
__declspec(dllexport) const QillqayPlugin* WINAPI QillqayPluginInit(const QillqayHost* host);
#endif
#ifdef __cplusplus
}
#endif
