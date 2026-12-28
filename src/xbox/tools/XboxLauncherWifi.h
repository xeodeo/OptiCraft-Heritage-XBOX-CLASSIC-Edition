#pragma once

// Install / update over the network for the launcher (XboxLauncher.cpp).
//
// The console pulls the newest build itself from the "ultima" GitHub release:
// manifest.txt lists every file (path, size, SHA-256, asset name). Files are
// fetched one by one over HTTPS into <path>.part, checked, and only when all of
// them are good do they replace the installed ones. Files that already match
// are skipped, so an update only downloads what changed. No zip.
// A download that stops keeps its .part; the next one continues it (HTTP Range),
// also after switching the console off.
//
// Everything happens on the console, like the Classic Xbox Store: the launcher
// checks for a newer build when the network comes up and the Update button (or
// Y) installs it. A page for a phone (port 80) exists behind XBOX_LAUNCHER_WEB,
// off by default.
namespace LauncherWifi
{
// The launcher's list shows 13 rows. Nothing here knows version names: any folder
// the release's list has is offered, so a new version needs no new launcher.
const int kMaxReleaseFolders = 13;

enum class State { Idle, Running, Done, Failed, Stopped };
enum class CheckState { NotYet, Checking, Done, Failed };

struct Progress
{
    State state;
    char version[24];        // folder being installed ("1.5.2"), "launcher" (only its files) or "todo" (all)
    char file[96];           // file being downloaded
    int fileIndex, fileCount;
    unsigned bytes, total;   // whole install, in bytes still to download
    unsigned speed;          // bytes per second, 0 until it is known
    char message[200];       // last status line
    char build[64];          // "# build ..." line of the manifest
};

// Starts the network and the web server on a background thread. Never blocks.
void start();
// The console's address ("192.168.0.3"), or "" while there is none.
void address(char* out, int size);
void progress(Progress& out);
// Starts an install in the background; false if one is already running.
bool startInstall(const char* version);
// Stops the running install soon after; the partial download is kept.
void cancel();
// Looks for a newer build (only the file list; files with no record are hashed
// once). start() runs it when the network comes up.
void startCheck();
CheckState checkState();
// Newer files for that folder ("1.5.2"), or for the launcher itself when folder is "".
bool updateAvailable(const char* folder);
void latestBuild(char* out, int size);
// Version folders the release has ("1.2.5", "1.5.2"...) and their size; 0 before the check is done.
int releaseFolders(char (*names)[24], unsigned* megabytes, int max);
// Where installs go: "D:\" (the launcher's folder), or "T:\wifi-prueba\" when D: is a disc.
void installRootPath(char* out, int size);
// Back to Idle after an install ended, well or not (the TV hides the result).
void clear();
// True once after an install finished, so the launcher re-reads its folders.
bool takeFinished();
#if XBOX_LAUNCHER_TEST
extern volatile long g_testSwapCut;   // n > 0: the console "loses power" after n files were swapped
extern volatile long g_testCluster;   // pretends the disk has clusters of this size
extern volatile long g_testClusterUsed, g_testNeedKb;   // what the space check counted
#endif
} // namespace LauncherWifi
