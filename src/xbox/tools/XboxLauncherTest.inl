// Scripted run of the launcher for xemu (XBOX_LAUNCHER_TEST=ON, never published).
// Included by XboxLauncher.cpp inside its anonymous namespace.
//
// D:\prueba.txt has one command per line; the next line's number is kept in T:\paso.txt,
// so a script goes on after a restart or a power cut. State goes to the PC as UDP lines
// (10.0.2.2:9998 is the PC seen from xemu; the real console logs to another port).
//
//   check             waits for the update check to end
//   end               waits for the running install to end
//   bytes <MB>        waits until that much is downloaded
//   pick <folder>     walks the list to that version with the pad
//   press <button>    A B Y UP DOWN LEFT RIGHT
//   sleep <ms>
//   mark <name>       tells the PC script (it changes the server or takes a picture)
//   fill <MB>         takes disk space until only that much is free; "fill -1" gives it back
//   hd                copies the launcher to the hard disk and starts it from there, where
//                     D: can be written like on a real console
//   reboot            opens the launcher again
//   swapcut <n>       resets the console when the next install has swapped n files
//   cluster <bytes>   counts the space with clusters of that size (0: the real one)
//   ls                logs every file under the install folder

extern "C" {
struct TestLaunchPage {
    DWORD type, titleId;
    char path[520];
    DWORD flags;
    char rest[4096 - 532];
};
extern __declspec(dllimport) TestLaunchPage* LaunchDataPage;
__declspec(dllimport) void* __stdcall MmAllocateContiguousMemory(ULONG bytes);
__declspec(dllimport) void __stdcall MmPersistContiguousMemory(void* base, ULONG bytes, BOOLEAN persist);
__declspec(dllimport) void __stdcall HalReturnToFirmware(int routine);
}

SOCKET g_testSocket = INVALID_SOCKET;

void testLog(const char* fmt, ...)
{
    if (g_testSocket == INVALID_SOCKET) {
        char ip[20];
        LauncherWifi::address(ip, sizeof(ip));
        if (!ip[0]) return;
        g_testSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    }
    char line[400];
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(line, sizeof(line) - 2, fmt, ap);
    va_end(ap);
    if (n > int(sizeof(line)) - 3) n = sizeof(line) - 3;
    line[n++] = '\n';
    sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(9998);
    to.sin_addr.s_addr = inet_addr("10.0.2.2");
    sendto(g_testSocket, line, n, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
}

void testList(const char* dir)
{
    char pattern[260];
    std::snprintf(pattern, sizeof(pattern), "%s*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char path[260];
        std::snprintf(path, sizeof(path), "%s%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            strcat(path, "\\");
            testList(path);
        } else {
            testLog("file %s %u", path, fd.nFileSizeLow);
            Sleep(2);   // UDP: a burst would lose lines
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void testCopyTree(const char* from, const char* to)
{
    CreateDirectoryA(to, NULL);
    char pattern[260];
    std::snprintf(pattern, sizeof(pattern), "%s\\*", from);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char a[260], b[260];
        std::snprintf(a, sizeof(a), "%s\\%s", from, fd.cFileName);
        std::snprintf(b, sizeof(b), "%s\\%s", to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            testCopyTree(a, b);
        } else {
            CopyFileA(a, b, FALSE);
            SetFileAttributesA(b, FILE_ATTRIBUTE_NORMAL);   // a disc's files are read-only
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void testFill(int leaveMb)
{
    const char* const paths[2] = {"T:\\ocupar1.bin", "T:\\ocupar2.bin"};
    for (const char* path : paths) DeleteFileA(path);
    ULARGE_INTEGER freeBytes;
    freeBytes.QuadPart = 0;
    if (leaveMb >= 0 && GetDiskFreeSpaceExA("T:\\", &freeBytes, NULL, NULL)) {
        // SetEndOfFile hands out the clusters without writing them. A FATX file holds
        // less than 4 GB, so two of them for the 5 GB partition of the test disk.
        long long left = static_cast<long long>(freeBytes.QuadPart) - leaveMb * 1048576ll;
        for (const char* path : paths) {
            const long long size = left > 0xC0000000ll ? 0xC0000000ll : left;
            if (size <= 0) break;
            HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            LONG high = 0;
            SetFilePointer(f, static_cast<LONG>(size), &high, FILE_BEGIN);
            testLog("fill ok=%d", SetEndOfFile(f));
            CloseHandle(f);
            left -= size;
        }
    }
    GetDiskFreeSpaceExA("T:\\", &freeBytes, NULL, NULL);
    testLog("free %u MB", static_cast<unsigned>(freeBytes.QuadPart / 1048576));
}

void testStartFromHd()
{
    testCopyTree("D:", "T:\\hd");
    if (!LaunchDataPage) LaunchDataPage = static_cast<TestLaunchPage*>(MmAllocateContiguousMemory(4096));
    MmPersistContiguousMemory(LaunchDataPage, 4096, TRUE);
    memset(LaunchDataPage, 0, 4096);
    LaunchDataPage->type = 0xFFFFFFFF;   // LDT_NONE
    std::snprintf(LaunchDataPage->path, sizeof(LaunchDataPage->path),
                  "\\Device\\Harddisk0\\Partition1\\TDATA\\ffff4f43\\hd;default.xbe");
    HalReturnToFirmware(2);
}

int testStep()
{
    std::vector<unsigned char> b;
    if (!readFile("T:\\paso.txt", b)) return 0;
    b.push_back(0);
    return atoi(reinterpret_cast<char*>(b.data()));
}

void testSaveStep(int step)
{
    char t[16];
    const int n = std::snprintf(t, sizeof(t), "%d", step);
    HANDLE f = CreateFileA("T:\\paso.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put = 0;
    WriteFile(f, t, n, &put, NULL);
    FlushFileBuffers(f);
    CloseHandle(f);
}

// Buttons of this frame. A press is one frame down and a few up, like a thumb.
unsigned testButtons(const State& st)
{
    static std::vector<std::string> lines;
    static int step = -1;
    static DWORD since = 0, waitUntil = 0, lastState = 0, minFree = 0xFFFFFFFF;
    const DWORD now = GetTickCount();
    char ip[20];
    LauncherWifi::address(ip, sizeof(ip));
    if (!ip[0]) return 0;   // nobody to tell yet
    LauncherWifi::Progress p;
    LauncherWifi::progress(p);
    MEMORYSTATUS ms;
    GlobalMemoryStatus(&ms);
    if (ms.dwAvailPhys < minFree) minFree = ms.dwAvailPhys;
    if (step < 0) {
        std::vector<unsigned char> b;
        readFile("D:\\prueba.txt", b);
        std::string line;
        for (unsigned char c : b) {
            if (c == '\n') { lines.push_back(line); line.clear(); }
            else if (c != '\r') line += char(c);
        }
        step = testStep();
        since = now;
        testLog("boot step=%d root=%s total=%u KB", step, g_root, static_cast<unsigned>(ms.dwTotalPhys / 1024));
    }
    if (now - lastState >= 1000) {
        lastState = now;
        testLog("state=%d file=%d/%d bytes=%u/%u speed=%u free=%u KB min=%u KB [%s]", int(p.state), p.fileIndex,
                p.fileCount, p.bytes, p.total, p.speed, static_cast<unsigned>(ms.dwAvailPhys / 1024),
                static_cast<unsigned>(minFree / 1024), p.message);
    }
    if (now < waitUntil || step >= static_cast<int>(lines.size())) return 0;

    const std::string& line = lines[step];
    const size_t sp = line.find(' ');
    const std::string cmd = line.substr(0, sp), arg = sp == std::string::npos ? "" : line.substr(sp + 1);
    unsigned bits = 0;
    bool done = true;
    if (cmd == "check") {
        const LauncherWifi::CheckState cs = LauncherWifi::checkState();
        done = cs == LauncherWifi::CheckState::Done || cs == LauncherWifi::CheckState::Failed;
        if (done) {
            char build[64];
            LauncherWifi::latestBuild(build, sizeof(build));
            testLog("check=%d build=[%s]", int(cs), build);
            for (int i = 0; i < g_versionCount; ++i)
                testLog("version [%s] newer=%d", g_versions[i].name, LauncherWifi::updateAvailable(g_versions[i].folder));
        }
    } else if (cmd == "end") {
        done = p.state != LauncherWifi::State::Running;
        if (done) testLog("END state=%d bytes=%u/%u [%s]", int(p.state), p.bytes, p.total, p.message);
        if (done) testLog("SPACE cluster=%d need=%d KB", int(LauncherWifi::g_testClusterUsed), int(LauncherWifi::g_testNeedKb));
    } else if (cmd == "bytes") {
        done = p.bytes >= static_cast<unsigned>(atoi(arg.c_str())) * 1048576u || p.state != LauncherWifi::State::Running;
    } else if (cmd == "pick") {
        done = g_versionCount == 0 || _stricmp(g_versions[st.selected].folder, arg.c_str()) == 0;
        if (!done && now - since > 15000) { testLog("FAIL pick %s", arg.c_str()); done = true; }
        if (!done) { bits = kDown; waitUntil = now + 200; }
    } else if (cmd == "press") {
        static const struct { const char* name; unsigned bit; } kNames[] = {
            {"A", kA}, {"B", kB}, {"Y", kY}, {"UP", kUp}, {"DOWN", kDown}, {"LEFT", kLeft}, {"RIGHT", kRight}};
        for (const auto& n : kNames)
            if (arg == n.name) bits = n.bit;
        waitUntil = now + 300;
    } else if (cmd == "sleep") {
        waitUntil = now + atoi(arg.c_str());
    } else if (cmd == "mark") {
        testLog("MARK %s", arg.c_str());
        waitUntil = now + 1500;   // time for the PC to act on it
    } else if (cmd == "fill") {
        testFill(atoi(arg.c_str()));
    } else if (cmd == "ls") {
        testList(g_root);
        testLog("ls done");
    } else if (cmd == "swapcut") {
        LauncherWifi::g_testSwapCut = atoi(arg.c_str());
    } else if (cmd == "cluster") {
        LauncherWifi::g_testCluster = atoi(arg.c_str());
    } else if (cmd == "reboot") {
        testSaveStep(step + 1);
        XLaunchNewImage("D:\\default.xbe", NULL);
    } else if (cmd == "hd") {
        testSaveStep(step + 1);
        testStartFromHd();
    }
    if (done) {
        testLog("done %d %s", step, line.c_str());
        ++step;
        since = now;
        testSaveStep(step);
    }
    return bits;
}
