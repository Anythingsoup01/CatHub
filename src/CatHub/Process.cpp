#include "CatHub/Process.h"

#include <cstdio>

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace CatHub {

#if defined(_WIN32)
namespace {
std::wstring Widen(const std::string &s) {
  if (s.empty())
    return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}
// One command line, each argument quoted as CreateProcess's parsing expects.
std::wstring CommandLine(const std::vector<std::string> &args) {
  std::wstring line;
  for (const std::string &a : args) {
    std::wstring quoted = L"\"";
    for (wchar_t c : Widen(a)) {
      if (c == L'"')
        quoted += L'\\';
      quoted += c;
    }
    line += quoted + L"\" ";
  }
  return line;
}
} // namespace

int Process::Stream(const std::vector<std::string> &args, const std::function<void(const std::string &)> &line,
                    const std::filesystem::path &directory) {
  SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
  HANDLE read = nullptr, write = nullptr;
  if (!CreatePipe(&read, &write, &sa, 0))
    return -1;
  SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
  STARTUPINFOW si{sizeof(si)};
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = si.hStdError = write;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
  PROCESS_INFORMATION pi{};
  std::wstring command = CommandLine(args);
  SetEnvironmentVariableW(L"GIT_TERMINAL_PROMPT", L"0");
  const BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                      directory.empty() ? nullptr : directory.wstring().c_str(), &si, &pi);
  CloseHandle(write);
  if (!started) {
    CloseHandle(read);
    return -1;
  }
  std::string pending;
  char buffer[4096];
  DWORD n = 0;
  while (ReadFile(read, buffer, sizeof(buffer), &n, nullptr) && n > 0) {
    pending.append(buffer, n);
    for (size_t nl; (nl = pending.find('\n')) != std::string::npos; pending.erase(0, nl + 1))
      line(pending.substr(0, nl > 0 && pending[nl - 1] == '\r' ? nl - 1 : nl));
  }
  if (!pending.empty())
    line(pending);
  CloseHandle(read);
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return (int)code;
}

bool Process::Launch(const std::vector<std::string> &args, const std::filesystem::path &directory) {
  STARTUPINFOW si{sizeof(si)};
  PROCESS_INFORMATION pi{};
  std::wstring command = CommandLine(args);
  if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP,
                      nullptr, directory.wstring().c_str(), &si, &pi))
    return false;
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return true;
}
#else
int Process::Stream(const std::vector<std::string> &args, const std::function<void(const std::string &)> &line,
                    const std::filesystem::path &directory) {
  if (args.empty())
    return -1;
  int fds[2];
  if (pipe(fds) != 0)
    return -1;
  const pid_t pid = fork();
  if (pid < 0) {
    close(fds[0]);
    close(fds[1]);
    return -1;
  }
  if (pid == 0) {
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    close(fds[0]);
    close(fds[1]);
    if (const int devNull = open("/dev/null", O_RDONLY); devNull >= 0)
      dup2(devNull, STDIN_FILENO);
    if (!directory.empty() && chdir(directory.c_str()) != 0)
      _exit(127);
    setenv("GIT_TERMINAL_PROMPT", "0", 1); // (a private repository fails instead of asking)
    std::vector<char *> argv;
    for (const std::string &a : args)
      argv.push_back(const_cast<char *>(a.c_str()));
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    _exit(127);
  }
  close(fds[1]);
  std::string pending;
  char buffer[4096];
  ssize_t n;
  while ((n = read(fds[0], buffer, sizeof(buffer))) > 0) {
    pending.append(buffer, (size_t)n);
    for (size_t nl; (nl = pending.find('\n')) != std::string::npos; pending.erase(0, nl + 1))
      line(pending.substr(0, nl));
  }
  if (!pending.empty())
    line(pending);
  close(fds[0]);
  int status = 0;
  waitpid(pid, &status, 0);
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

bool Process::Launch(const std::vector<std::string> &args, const std::filesystem::path &directory) {
  if (args.empty())
    return false;
  // Twice forked: the editor isn't CatHub's child (no zombie, and it outlives CatHub).
  const pid_t child = fork();
  if (child < 0)
    return false;
  if (child == 0) {
    if (fork() == 0) {
      setsid();
      if (!directory.empty() && chdir(directory.c_str()) != 0)
        _exit(127);
      std::vector<char *> argv;
      for (const std::string &a : args)
        argv.push_back(const_cast<char *>(a.c_str()));
      argv.push_back(nullptr);
      execvp(argv[0], argv.data());
      _exit(127);
    }
    _exit(0);
  }
  int status = 0;
  waitpid(child, &status, 0);
  return true;
}
#endif

int Process::Run(const std::vector<std::string> &args, std::string &output, const std::filesystem::path &directory) {
  return Stream(args, [&output](const std::string &l) { output += l + "\n"; }, directory);
}

} // namespace CatHub
