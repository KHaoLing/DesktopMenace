// Use the actual menu/pause/shutdown helpers against a delayed IFolderView.
// Every successful Item call returns a distinct allocation, like Explorer.
#define API extern "C"
#include <cassert>
#include <cstdio>
#include <vector>
#include "main.cpp"

struct Placement {
    int id;
    POINT target;
};
static std::vector<POINT> layout;
static std::vector<Placement> queue;
static bool autoArrange, failSubmit;
static int scans, requests, owned, releases, failRead = -1;
static u64 ms, applyAt;
static int messages;
static unsigned period;

static U releaseView(void*) {
    releases++;
    return 0;
}
static HR itemCount(void*, int flags, I* n) {
    assert(flags == 2);
    ++scans;
    *n = (I)layout.size();
    return 0;
}
static HR item(void*, int i, void** out) {
    *out = new int(i);
    ++owned;
    return 0;
}
static HR position(void*, void* ptr, POINT* p) {
    int i = *(int*)ptr;
    if (failRead == i || (unsigned)i >= layout.size())
        return -1;
    *p = layout[i];
    return 0;
}
static HR spacing(void*, POINT* out) {
    *out = {80, 80};
    return 0;
}
static HR autoMode(void*) {
    return autoArrange ? 0 : 1;
}
static HR place(void*, U n, void** ids, POINT* targets, U flags) {
    assert(!autoArrange && n && flags == platform::DesktopIcons::PositionOnly);
    ++requests;
    if (failSubmit)
        return -1;
    for (U i = 0; i < n; ++i)
        queue.push_back({*(int*)ids[i], targets[i]});
    return 0;
}
static void applyOne() {
    auto p = queue.back();
    queue.pop_back();
    layout[p.id] = p.target;
}
static void applyAll() {
    while (!queue.empty())
        applyOne();
}

extern "C" {
B ILIsEqual(const void* a, const void* b) {
    return *(const int*)a == *(const int*)b;
}
void CoTaskMemFree(void* p) {
    if (p)
        --owned;
    delete (int*)p;
}
B IsWindow(H h) {
    return h != nullptr;
}
B ClientToScreen(H, POINT*) {
    return 1;
}
B GetClientRect(H, RECT* r) {
    *r = {0, 0, 3840, 2160};
    return 1;
}
H MonitorFromPoint(POINT, D) {
    return (H)1;
}
H FindWindowExW(H, H, const W*, const W*) {
    return nullptr;
}
HR CoCreateInstance(const GUID&, void*, D, const GUID&, void**) {
    return -1;
}
u64 GetTickCount64() {
    return ms;
}
void Sleep(D delay) {
    ms += delay;
    if (applyAt && ms >= applyAt)
        applyAll();
}
B Shell_NotifyIconW(D, NID* n) {
    assert(n->info[0]);
    ++messages;
    return 1;
}
WP SetTimer(H, WP id, U requested, void*) {
    period = requested;
    return id;
}
B KillTimer(H, WP) {
    period = 0;
    return 1;
}
}

static void check(u64 elapsed) {
    ms += elapsed;
    now = ms;
    pollIcons();
}
static void moveAndConfirm(int i) {
    POINT pos = layout[i];
    assert(desktopIcons.move({pos.x + 40, pos.y + 40}, 1, ms));
    assert(queue.size() == 1);
    applyOne();
    check(100);
    assert(!desktopIcons.busy());
}
static void attach() {
    static void* vtable[17] = {};
    vtable[2] = (void*)releaseView;
    vtable[6] = (void*)item;
    vtable[7] = (void*)itemCount;
    vtable[11] = (void*)position;
    vtable[12] = (void*)spacing;
    vtable[14] = (void*)autoMode;
    vtable[16] = (void*)place;
    static void** view = vtable;
    desktopIcons.folder = &view;
    desktopIcons.viewWindow = (H)1;
}

int main() {
    auto& icons = desktopIcons;
    ms = 20000;
    attach();
    layout = {{80, 80}, {80, 320}, {80, 560}};
    // Request restore before even the original move is visible.
    assert(icons.move({120, 120}, 1, ms));
    paused = 1;
    restore(true);
    assert(icons.busy() && !messages && !icons.saved && period == icons.CheckMs);
    check(100);
    assert(!messages && requests == 1);
    applyOne();
    check(100);
    assert(icons.verifying && icons.saved == 1 && requests == 2 && queue.size() == 1);
    restore(true);
    assert(requests == 2 && !messages);
    check(300);
    assert(!messages && icons.saved && !icons.restored);
    applyAll();
    check(100);
    assert(!icons.busy() && !icons.saved && icons.restored == 1 && messages == 1 && layout[0].x == 80);
    paused = 0;
    // Repeated moves of a single item collapse. Multiple items restore in
    // a single call, even when Explorer applies the batch in stages.
    moveAndConfirm(0);
    moveAndConfirm(0);
    moveAndConfirm(1);
    assert(icons.saved == 2 && layout[0].x == 240);
    int scansBefore = scans, callsBefore = requests;
    restore(true);
    assert(scans == scansBefore + 1 && requests == callsBefore + 1 && queue.size() == 2);
    assert(!icons.move({120, 600}, 1, ms));
    applyOne();
    check(100);
    assert(icons.restored == 1 && icons.verifying && messages == 1);
    applyOne();
    check(100);
    assert(scans == scansBefore + 1 && icons.restored == 2 && !icons.saved && messages == 2);
    assert(layout[0].x == 80 && layout[1].x == 80);

    // Respect user edits and occupied original positions. Retry after clearing.
    moveAndConfirm(0);
    moveAndConfirm(1);
    layout[0].x = 960;
    layout[2] = {80, 320};
    restore();
    assert(!icons.busy() && icons.saved == 1 && queue.empty() && layout[0].x == 960);
    layout[2] = {80, 560};
    autoArrange = true;
    restore();
    assert(icons.saved == 1 && queue.empty());
    autoArrange = false;
    failRead = 2;
    restore();
    assert(icons.saved == 1 && queue.empty());
    failRead = -1;
    failSubmit = true;
    restore();
    assert(!icons.busy() && icons.saved == 1 && queue.empty());
    failSubmit = false;
    restore(true);
    queue.clear(); // Explorer silently loses this request.
    check(1500);
    assert(icons.saved == 1 && !icons.busy() && !icons.restored && messages == 3);
    restore(true);
    applyAll();
    failRead = 1;
    check(100);
    assert(icons.busy() && !icons.restored);
    failRead = -1;
    check(100);
    assert(!icons.busy() && !icons.saved && icons.restored == 1 && messages == 4);
    // Never claim an independent user move as a successful swipe.
    assert(icons.move({120, 600}, 1, ms));
    queue.clear();
    layout[2].x = 1234;
    check(1500);
    assert(!icons.busy() && !icons.saved && !queue.size());
    layout.resize(icons.MaxItems + 1, {480, 800});
    assert(!icons.move({120, 360}, 1, ms) && queue.empty());
    layout.resize(3);
    // Normal exit, with both the forward and reverse moves delayed.
    assert(icons.move({120, 360}, 1, ms));
    applyAt = ms + 200;
    finishIcons();
    assert(owned == 0 && releases == 1 && layout[1].x == 80 && queue.empty());
    // One bounded timeout for a whole batch, including shutdown.
    attach();
    applyAt = 0;
    moveAndConfirm(0);
    moveAndConfirm(1);
    const u64 begin = ms;
    finishIcons();
    assert(ms - begin == icons.TimeoutMs && releases == 2 && !owned && queue.size() == 2);

    // A full desktop snapshot and a full undo list still cost one scan and
    // one submission. Simulate Explorer applying only eight items per poll.
    queue.clear();
    attach();
    layout.clear();
    for (int i = 0; i < icons.MaxItems; ++i)
        layout.push_back({(i % 24) * 160 + 8, (i / 24) * 80 + 8});
    const auto original = layout;
    for (int i = 0; i < icons.MaxUndo; ++i)
        moveAndConfirm(i);
    assert(icons.saved == icons.MaxUndo && !icons.move({48, 48}, 1, ms));
    scansBefore = scans;
    callsBefore = requests;
    restore(true);
    assert(queue.size() == icons.MaxUndo);
    while (!queue.empty()) {
        for (int i = 0; i < 8 && !queue.empty(); ++i)
            applyOne();
        check(150);
        assert((int)queue.size() == icons.saved && icons.restored + icons.saved == icons.MaxUndo);
        assert(icons.busy() == !queue.empty());
        assert(scans == scansBefore + 1 && requests == callsBefore + 1);
    }
    for (int i = 0; i < icons.MaxItems; ++i)
        assert(icons.same(layout[i], original[i]));
    finishIcons();
    assert(!owned && releases == 3);
    puts("Explorer simulation: delayed move/restore, pause, 64-item batch on 512 icons, retry, user edits, "
         "shutdown and PIDL lifetime passed.");
}
