// BotModLauncher: starts FEAR2.exe and loads bin\botmod.dll into it. Changes no game files.
#include <windows.h>
#include <string>
static int fail(const wchar_t*m){wchar_t b[512];wsprintfW(b,L"%s\n\nError code %lu",m,GetLastError());MessageBoxW(0,b,L"BotMod",MB_ICONERROR);return 1;}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR args,int){
  wchar_t me[MAX_PATH];GetModuleFileNameW(0,me,MAX_PATH);std::wstring d(me);d=d.substr(0,d.find_last_of(L'\\')); // BotMod
  std::wstring game=d.substr(0,d.find_last_of(L'\\')),exe=game+L"\\FEAR2.exe",dll=d+L"\\bin\\botmod.dll";
  if(GetFileAttributesW(dll.c_str())==INVALID_FILE_ATTRIBUTES)return fail(L"BotMod\\bin\\botmod.dll is missing.");
  std::wstring cmd=L"\""+exe+L"\" "+args;STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;
  if(!CreateProcessW(exe.c_str(),&cmd[0],0,0,0,CREATE_SUSPENDED,0,game.c_str(),&si,&pi))return fail(L"Could not start FEAR2.exe.");
  size_t n=(dll.size()+1)*2;void*r=VirtualAllocEx(pi.hProcess,0,n,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);DWORD rc=0;HANDLE t=0;
  if(r&&WriteProcessMemory(pi.hProcess,r,dll.c_str(),n,0))
    t=CreateRemoteThread(pi.hProcess,0,0,(LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32"),"LoadLibraryW"),r,0,0);
  if(t){WaitForSingleObject(t,15000);GetExitCodeThread(t,&rc);}
  if(!rc){TerminateProcess(pi.hProcess,1);return fail(L"Could not load botmod.dll into the game.");}
  ResumeThread(pi.hThread);return 0;}
