#pragma once
// Read-only identifiers from releases through 0.17.0. Never use these
// for new documents, DLL exports or the visible name of the application.
namespace legacy {
inline constexpr wchar_t imagePrefix[]=L"qellqay-";
inline constexpr char definition[]="[qellqay-";
inline constexpr char pluginEntry[]="QellqayPluginInit";
inline constexpr wchar_t profile[]=L"\\Qellqay\\Qellqay.ini";
inline constexpr char section[]="[Qellqay]";
inline constexpr char light[]="qellqay-claro";
inline constexpr char dark[]="qellqay-oscuro";
}
