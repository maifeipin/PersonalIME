#include <windows.h>
#include <iostream>
#include <thread>
#include "../src/tsf_client/candidate_window.h"

HINSTANCE g_hInst = nullptr;
LONG g_cDllRef = 0;

#define CHECK_EQ(actual, expected, desc) \
    do { \
        if ((actual) != (expected)) { \
            std::wcerr << L"[FAIL] " << desc << L": expected " << (expected) \
                       << L", got " << (actual) << L" (line " << __LINE__ << L")\n"; \
            return 1; \
        } \
    } while (false)

int main() {
    SetConsoleOutputCP(CP_UTF8);
    g_hInst = GetModuleHandleW(nullptr);

    std::wcout << L"=== Testing Candidate Window Class RefCount Safety ===" << std::endl;

    // 1. Initial count must be 0
    CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Initial s_cClassRef must be 0");

    // 2. Unused window constructed and destroyed multiple times
    {
        CCandidateWindow window;
        window.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy on unused window must not decrement below 0");
        window.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Repeated Destroy must be idempotent");
    }
    CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destructor of unused window must not decrement");
    std::wcout << L"[PASS] Verified: Unused window destruction is 100% idempotent (refs=0)." << std::endl;

    // A search/edit child must resolve to its root owner without taking focus.
    {
        HWND a = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 80, 40, nullptr, nullptr, g_hInst, nullptr);
        HWND b = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 80, 40, nullptr, nullptr, g_hInst, nullptr);
        HWND child = CreateWindowW(L"EDIT", L"", WS_CHILD, 0, 0, 60, 20, a, nullptr, g_hInst, nullptr);
        CHECK_EQ(a && b && child, true, L"Host windows created");
        CCandidateWindow win;
        CandidateDisplaySnapshot snap;
        snap.candidates = { L"1. Test" };
        HWND focus = GetFocus();
        win.Show(snap, {100, 100}, child);
        CHECK_EQ(GetWindow(win.GetHwnd(), GW_OWNER), a, L"Child edit resolves to root owner");
        CHECK_EQ(GetFocus(), focus, L"Popup does not take focus");
        win.SetPreeditDisplayMode(PreeditDisplayMode::Disabled);
        CHECK_EQ(GetWindow(win.GetHwnd(), GW_OWNER), a, L"Relayout retains owner");
        win.Show(snap, {110, 100}, b);
        CHECK_EQ(GetWindow(win.GetHwnd(), GW_OWNER), b, L"New host owns popup");
        DestroyWindow(a);
        CHECK_EQ(IsWindow(win.GetHwnd()), TRUE, L"Old host no longer owns popup");
        DestroyWindow(b);
        CHECK_EQ(win.GetHwnd() == nullptr, true, L"Host destruction clears popup handle");
        win.Show(snap, {120, 100});
        CHECK_EQ(IsWindow(win.GetHwnd()), TRUE, L"No-host fallback recreates popup");
        CHECK_EQ(GetWindow(win.GetHwnd(), GW_OWNER) == nullptr, true, L"No stale owner");
    }
    // 3. Single window show and multiple destroys
    {
        CCandidateWindow window;
        std::vector<std::wstring> cands = { L"1. 测试", L"2. 验证" };
        POINT pt = { 100, 100 };
        window.Show(cands, pt);
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 1, L"Show must increment class ref to 1");

        window.Hide();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 1, L"Hide does not destroy class ref");

        window.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");

        window.Destroy(); // Call again
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Second destroy on shown window must not decrement below 0");
    }
    CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"After scope exit, refs remains 0");
    std::wcout << L"[PASS] Verified: Show + multiple Destroy() calls return to exactly refs=0." << std::endl;

    // 4. Two concurrent windows
    {
        CCandidateWindow win1;
        CCandidateWindow win2;
        std::vector<std::wstring> cands = { L"1. A" };
        POINT pt = { 100, 100 };
        win1.Show(cands, pt);
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 1, L"win1 show -> refs=1");

        win2.Show(cands, pt);
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 2, L"win2 show -> refs=2");

        win1.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 1, L"win1 destroy -> refs=1");

        win2.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"win2 destroy -> refs=0");
    }
    CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"All windows destroyed -> refs=0");
    std::wcout << L"[PASS] Verified: Multiple window instances correctly manage shared class ref." << std::endl;

    // 5. Manager button geometry, non-activation focus safety, hover & click callback
    {
        CCandidateWindow win;
        std::vector<std::wstring> cands = { L"1. 候选一", L"2. 候选二" };
        POINT pt = { 100, 100 };
        win.Show(cands, pt);

        // Force paint message to establish layout
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);

        RECT rcBtn = win.GetMoreButtonRect();
        int btnWidth = rcBtn.right - rcBtn.left;
        int btnHeight = rcBtn.bottom - rcBtn.top;
        CHECK_EQ(btnWidth > 18, true, L"More button width must be > 18px");
        CHECK_EQ(btnHeight > 0, true, L"More button height must be > 0");

        // Focus preservation check: must return MA_NOACTIVATE
        LRESULT actRes = SendMessageW(win.GetHwnd(), WM_MOUSEACTIVATE, (WPARAM)win.GetHwnd(), MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN));
        CHECK_EQ(actRes, MA_NOACTIVATE, L"WM_MOUSEACTIVATE must return MA_NOACTIVATE to preserve host application focus");

        // Hover test
        POINT insidePt = { (rcBtn.left + rcBtn.right) / 2, (rcBtn.top + rcBtn.bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_MOUSEMOVE, 0, MAKELPARAM(insidePt.x, insidePt.y));
        CHECK_EQ(win.IsHoveringMoreButton(), true, L"Mouse move over more button must set hover");

        SendMessageW(win.GetHwnd(), WM_MOUSELEAVE, 0, 0);
        CHECK_EQ(win.IsHoveringMoreButton(), false, L"Mouse leave must clear hover");

        // Click more button -> opens non-activating menu, then click Manager item inside menu
        bool mgrClicked = false;
        win.SetOnOpenManager([&]() { mgrClicked = true; });

        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(insidePt.x, insidePt.y));
        CHECK_EQ(win.IsPressedMoreButton(), true, L"LButtonDown inside more button must set pressed");

        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(insidePt.x, insidePt.y));
        CHECK_EQ(win.IsPressedMoreButton(), false, L"LButtonUp must clear pressed");
        CHECK_EQ(win.IsMenuOpen(), true, L"Clicking more button opens overflow menu");

        RECT rcMgrItem = win.GetMenuManagerItemRect();
        POINT ptMgrItem = { (rcMgrItem.left + rcMgrItem.right) / 2, (rcMgrItem.top + rcMgrItem.bottom) / 2 };
        SendMessageW(win.GetMenuHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptMgrItem.x, ptMgrItem.y));
        SendMessageW(win.GetMenuHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptMgrItem.x, ptMgrItem.y));
        CHECK_EQ(mgrClicked, true, L"Clicking manager item in menu must invoke OnOpenManager");
        CHECK_EQ(win.IsMenuOpen(), false, L"Menu must close after triggering manager item");
        CHECK_EQ(IsWindowVisible(win.GetHwnd()), FALSE, L"Window must be hidden after triggering manager button");

        win.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Overflow button & menu preserve host focus (MA_NOACTIVATE) and handle manager click." << std::endl;

    // 6. Plugin items inside overflow menu rendering, count, and execution callback test
    {
        CCandidateWindow win;
        CHECK_EQ(win.GetPlugins().size(), 3, L"Default plugins count must be 3 (calc, paint, edge)");
        std::vector<std::wstring> cands = { L"1. 测试候选" };
        POINT pt = { 100, 100 };
        win.Show(cands, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);

        uint32_t executedId = 0;
        win.SetOnExecutePlugin([&](const CandidatePluginItem& item) {
            executedId = item.id;
        });

        const auto& plugins = win.GetPlugins();
        CHECK_EQ(plugins[0].name, L"计算器", L"Plugin 0 must be 计算器");
        CHECK_EQ(plugins[1].name, L"画图", L"Plugin 1 must be 画图");
        CHECK_EQ(plugins[2].name, L"Edge浏览器", L"Plugin 2 must be Edge浏览器");

        // Open more menu and click plugin 0 (calc)
        RECT rcMore = win.GetMoreButtonRect();
        POINT ptMore = { (rcMore.left + rcMore.right) / 2, (rcMore.top + rcMore.bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptMore.x, ptMore.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptMore.x, ptMore.y));
        CHECK_EQ(win.IsMenuOpen(), true, L"More menu opens for plugin execution");

        RECT rcP0 = win.GetMenuPluginItemRect(0);
        POINT ptP0 = { (rcP0.left + rcP0.right) / 2, (rcP0.top + rcP0.bottom) / 2 };
        SendMessageW(win.GetMenuHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptP0.x, ptP0.y));
        SendMessageW(win.GetMenuHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptP0.x, ptP0.y));
        CHECK_EQ(executedId, 1, L"Clicking plugin 0 in menu must trigger OnExecutePlugin with id=1");
        CHECK_EQ(win.IsMenuOpen(), false, L"Menu closes after executing plugin");

        win.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Plugin list loaded in overflow drawer and executes cleanly." << std::endl;

    // 7. Candidate selection (keyboard SetSelectedIndex, mouse hover selection, click commit & wheel scroll)
    {
        CCandidateWindow win;
        std::vector<std::wstring> cands = { L"1. 人人", L"2. 输入法", L"3. 测试 [cs]" };
        POINT pt = { 100, 100 };
        win.Show(cands, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);

        CHECK_EQ(win.GetCandidateCount(), 3, L"Candidate count must be 3");
        CHECK_EQ(win.GetSelectedIndex(), 0, L"Initial selected index must be 0");
        CHECK_EQ((int)win.GetCandidateRects().size(), 3, L"Candidate rects size must match candidate count");

        // Programmatic / Keyboard selection switch
        win.SetSelectedIndex(1);
        CHECK_EQ(win.GetSelectedIndex(), 1, L"SetSelectedIndex(1) must update selected index to 1");
        win.SetSelectedIndex(99);
        CHECK_EQ(win.GetSelectedIndex(), 2, L"SetSelectedIndex out-of-range must clamp to last candidate");
        win.SetSelectedIndex(-5);
        CHECK_EQ(win.GetSelectedIndex(), 0, L"SetSelectedIndex negative must clamp to 0");

        // Mouse hover over candidate 2 switches active selection
        const auto& rects = win.GetCandidateRects();
        POINT ptCand2 = { (rects[2].left + rects[2].right) / 2, (rects[2].top + rects[2].bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_MOUSEMOVE, 0, MAKELPARAM(ptCand2.x, ptCand2.y));
        CHECK_EQ(win.GetHoveredIndex(), 2, L"Hovering candidate 2 must set hoveredIndex=2");
        CHECK_EQ(win.GetSelectedIndex(), 2, L"Hovering candidate 2 must switch selectedIndex=2");

        // Mouse click on candidate 1 triggers OnSelectCandidate(1)
        int selectedCallbackIdx = -1;
        win.SetOnSelectCandidate([&](int idx) {
            selectedCallbackIdx = idx;
        });
        POINT ptCand1 = { (rects[1].left + rects[1].right) / 2, (rects[1].top + rects[1].bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_MOUSEMOVE, 0, MAKELPARAM(ptCand1.x, ptCand1.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptCand1.x, ptCand1.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptCand1.x, ptCand1.y));
        CHECK_EQ(selectedCallbackIdx, 1, L"Clicking candidate 1 must invoke OnSelectCandidate(1)");

        // Mouse wheel scroll triggers OnPageScroll
        int scrollDirection = 0; // 1 = nextPage, -1 = prevPage
        win.SetOnPageScroll([&](bool nextPage) {
            scrollDirection = nextPage ? 1 : -1;
        });
        SendMessageW(win.GetHwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(ptCand1.x, ptCand1.y));
        CHECK_EQ(scrollDirection, 1, L"Wheel down (-WHEEL_DELTA) must trigger OnPageScroll(nextPage=true)");
        SendMessageW(win.GetHwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(ptCand1.x, ptCand1.y));
        CHECK_EQ(scrollDirection, -1, L"Wheel up (+WHEEL_DELTA) must trigger OnPageScroll(nextPage=false)");

        win.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Candidate keyboard/mouse selection switch, click commit, and wheel paging." << std::endl;

    // 7a. A stationary pointer must not select whichever candidate appears
    // beneath it when the popup/page changes or Windows synthesizes a move.
    {
        struct RestoreCursor {
            POINT point{};
            bool valid = GetCursorPos(&point) != FALSE;
            ~RestoreCursor() { if (valid) SetCursorPos(point.x, point.y); }
        } restoreCursor;
        CCandidateWindow win;
        CandidateDisplaySnapshot snap{};
        snap.candidates = { L"1. 首选", L"2. 次选", L"3. 鼠标下的词" };
        snap.raw_input = L"ceshi";
        snap.preview_text = L"首选";
        snap.candidate_version = 1;
        snap.initial_selected_index = 0;
        POINT anchor{100, 100};
        win.Show(snap, anchor);
        RECT target = win.GetCandidateRects()[2];
        POINT cursor{(target.left + target.right) / 2, (target.top + target.bottom) / 2};
        ClientToScreen(win.GetHwnd(), &cursor);
        CHECK_EQ(SetCursorPos(cursor.x, cursor.y) != FALSE, true, L"Place pointer before showing new page");
        win.Show(snap, anchor);

        auto sendMoveAtCursor = [&]() {
            POINT pt{};
            GetCursorPos(&pt);
            ScreenToClient(win.GetHwnd(), &pt);
            LPARAM position = MAKELPARAM(pt.x, pt.y);
            SendMessageW(win.GetHwnd(), WM_MOUSEMOVE, 0, position);
            return position;
        };
        sendMoveAtCursor();
        sendMoveAtCursor();
        CHECK_EQ(win.GetHoveredIndex(), -1, L"Stationary pointer must not create hover on popup show");
        CHECK_EQ(win.GetSelectedIndex(), 0, L"Synthetic moves must preserve first candidate");
        CHECK_EQ(win.GetSnapshot().preview_text, std::wstring(L"首选"), L"Stationary pointer must preserve preedit preview");

        // One real screen-pixel movement is enough; no arbitrary delay or
        // requirement to first leave the candidate window is imposed.
        CHECK_EQ(SetCursorPos(cursor.x + 1, cursor.y) != FALSE, true, L"Move pointer into candidate");
        LPARAM movedPosition = sendMoveAtCursor();
        CHECK_EQ(win.GetHoveredIndex(), 2, L"Real movement must enable hover selection");
        CHECK_EQ(win.GetSelectedIndex(), 2, L"Real movement must select hovered candidate");
        win.SetSelectedIndex(1);
        SendMessageW(win.GetHwnd(), WM_MOUSEMOVE, 0, movedPosition);
        CHECK_EQ(win.GetSelectedIndex(), 1, L"Duplicate move must not undo keyboard selection");

        ++snap.candidate_version;
        win.Show(snap, anchor);
        sendMoveAtCursor();
        CHECK_EQ(win.GetSelectedIndex(), 0, L"New candidate snapshot must require new pointer movement");
        anchor.x += 8;
        win.Show(snap, anchor);
        sendMoveAtCursor();
        CHECK_EQ(win.GetSelectedIndex(), 0, L"Moving popup beneath stationary pointer must not select a word");
        CHECK_EQ(win.GetHoveredIndex(), -1, L"Relayout must not create hover");
        win.Hide();
        win.Show(snap, anchor);
        sendMoveAtCursor();
        CHECK_EQ(win.GetSelectedIndex(), 0, L"Hide/show must reset pointer baseline");

        // An explicit click remains intentional even without a preceding move.
        int clicked = -1;
        win.SetOnSelectCandidate([&](int index) { clicked = index; });
        target = win.GetCandidateRects()[2];
        LPARAM click = MAKELPARAM((target.left + target.right) / 2, (target.top + target.bottom) / 2);
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, click);
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, click);
        CHECK_EQ(clicked, 2, L"Explicit candidate click must still commit normally");
        win.Destroy();
    }
    std::wcout << L"[PASS] Verified: Stationary pointer cannot change candidates on show, refresh, or relayout." << std::endl;

    // 8. Paging arrow buttons (< and >) rendering, hit test, and click callbacks
    {
        CCandidateWindow win;
        CandidateDisplaySnapshot snap;
        snap.page_index = 0;
        snap.page_count = 3;
        snap.candidate_version = 10;
        snap.candidates = { L"1. 第一页A", L"2. 第一页B" };

        POINT pt = { 100, 100 };
        win.Show(snap, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);

        RECT rcPrev = win.GetPrevButtonRect();
        RECT rcNext = win.GetNextButtonRect();
        CHECK_EQ((rcPrev.right - rcPrev.left) >= 18, true, L"Prev button width >= 18px");
        CHECK_EQ((rcNext.right - rcNext.left) >= 18, true, L"Next button width >= 18px");

        // Page 0 of 3: Prev must be disabled, Next must be enabled
        CHECK_EQ(win.IsPrevButtonEnabled(), false, L"Page 0 of 3: Prev button must be disabled");
        CHECK_EQ(win.IsNextButtonEnabled(), true, L"Page 0 of 3: Next button must be enabled");

        bool pageScrolled = false;
        bool scrolledNext = false;
        win.SetOnPageScrollSnapshot([&](const CandidateDisplaySnapshot&, bool nextPage) {
            pageScrolled = true;
            scrolledNext = nextPage;
        });

        // Click disabled Prev button -> must NOT scroll
        POINT ptPrev = { (rcPrev.left + rcPrev.right) / 2, (rcPrev.top + rcPrev.bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptPrev.x, ptPrev.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptPrev.x, ptPrev.y));
        CHECK_EQ(pageScrolled, false, L"Clicking disabled Prev button must not trigger page scroll");

        // Click enabled Next button -> must scroll to next page
        POINT ptNext = { (rcNext.left + rcNext.right) / 2, (rcNext.top + rcNext.bottom) / 2 };
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptNext.x, ptNext.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(pageScrolled, true, L"Clicking enabled Next button must trigger page scroll");
        CHECK_EQ(scrolledNext, true, L"Scrolled direction must be next (true)");

        // Switch to Page 1 of 3: Both Prev and Next enabled
        snap.page_index = 1;
        win.Show(snap, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);
        CHECK_EQ(win.IsPrevButtonEnabled(), true, L"Page 1 of 3: Prev button must be enabled");
        CHECK_EQ(win.IsNextButtonEnabled(), true, L"Page 1 of 3: Next button must be enabled");

        pageScrolled = false;
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptPrev.x, ptPrev.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptPrev.x, ptPrev.y));
        CHECK_EQ(pageScrolled, true, L"Clicking enabled Prev button on page 1 must trigger scroll");
        CHECK_EQ(scrolledNext, false, L"Scrolled direction must be prev (false)");

        // Switch to Page 2 of 3 (last page): Prev enabled, Next disabled
        snap.page_index = 2;
        win.Show(snap, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);
        CHECK_EQ(win.IsPrevButtonEnabled(), true, L"Page 2 of 3: Prev button must be enabled");
        CHECK_EQ(win.IsNextButtonEnabled(), false, L"Page 2 of 3: Next button must be disabled");

        pageScrolled = false;
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptNext.x, ptNext.y));
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(pageScrolled, false, L"Clicking disabled Next button on last page must not trigger scroll");

        win.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Candidate window paging arrows (< and >) rendering, state enable/disable, and mouse click navigation." << std::endl;

    // 9. Regression test: Arrow press lifecycle bound to candidate snapshot and cancelled across Refresh/Hide/Capture loss
    {
        CCandidateWindow win;
        CandidateDisplaySnapshot snapA;
        snapA.session_id = 1;
        snapA.context_id = 100;
        snapA.candidate_version = 10;
        snapA.page_index = 0;
        snapA.page_count = 3;
        snapA.candidates = { L"1. 候选A" };

        POINT pt = { 100, 100 };
        win.Show(snapA, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);

        int scrollCalls = 0;
        uint64_t scrolledContext = 0;
        win.SetOnPageScrollSnapshot([&](const CandidateDisplaySnapshot& s, bool) {
            scrollCalls++;
            scrolledContext = s.context_id;
        });

        RECT rcNext = win.GetNextButtonRect();
        POINT ptNext = { (rcNext.left + rcNext.right) / 2, (rcNext.top + rcNext.bottom) / 2 };

        // Test 9.1: Down(A) -> Show(B) -> Up: must NOT trigger page scroll on new snapshot B
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(win.IsPressedNextButton(), true, L"LButtonDown on Next button sets pressed state");

        CandidateDisplaySnapshot snapB = snapA;
        snapB.context_id = 200;
        snapB.candidate_version = 20;
        snapB.candidates = { L"1. 候选B" };
        win.Show(snapB, pt);

        CHECK_EQ(win.IsPressedNextButton(), false, L"Show with new snapshot must cancel previous pressed state");
        CHECK_EQ(GetCapture() == win.GetHwnd(), false, L"Show must release any existing mouse capture");

        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(scrollCalls, 0, L"Mouse Up after snapshot refresh must NOT trigger scroll");

        // Test 9.2: Down(A) -> Hide: must clear pressed and release capture
        win.Show(snapA, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(win.IsPressedNextButton(), true, L"Next button pressed before Hide");

        win.Hide();
        CHECK_EQ(win.IsPressedNextButton(), false, L"Hide must reset Next button pressed state");
        CHECK_EQ(GetCapture() == win.GetHwnd(), false, L"Hide must release mouse capture");

        // Test 9.3: Hide -> Show(B) -> Up: must NOT trigger scroll
        win.Show(snapB, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);
        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(scrollCalls, 0, L"Mouse Up after Hide-Show sequence must NOT trigger scroll");

        // Test 9.4: Down -> WM_CAPTURECHANGED (capture lost) -> Up: must NOT trigger scroll
        win.Show(snapA, pt);
        SendMessageW(win.GetHwnd(), WM_PAINT, 0, 0);
        SendMessageW(win.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(win.IsPressedNextButton(), true, L"Next button pressed before capture loss");

        SendMessageW(win.GetHwnd(), WM_CAPTURECHANGED, 0, 0);
        CHECK_EQ(win.IsPressedNextButton(), false, L"WM_CAPTURECHANGED must reset pressed state");

        SendMessageW(win.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptNext.x, ptNext.y));
        CHECK_EQ(scrollCalls, 0, L"Mouse Up after capture loss must NOT trigger scroll");

        win.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Paging arrow press lifecycle strictly bound to snapshot, cancels on Refresh/Hide/Capture loss." << std::endl;

    // 10. Stage 7.1b: Preedit Header DisplayMode, Pure Text Extraction, Live Selection Sync & Press Mutation Guards
    {
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"1. 大家 [dw]"), std::wstring(L"大家"), L"ExtractCandidateCoreText strips index and reverse code");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"2. 达伽马"), std::wstring(L"达伽马"), L"ExtractCandidateCoreText strips index without reverse code");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"10. 测试词 [cs]"), std::wstring(L"测试词"), L"ExtractCandidateCoreText strips multi-digit index");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"1. foo[bar]"), std::wstring(L"foo[bar]"), L"ExtractCandidateCoreText preserves legitimate brackets inside candidate text");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"1. foo[bar] [fb]"), std::wstring(L"foo[bar]"), L"ExtractCandidateCoreText strips only trailing reverse code hint");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"2. [表情]"), std::wstring(L"[表情]"), L"ExtractCandidateCoreText preserves bracketed candidate text");
        CHECK_EQ(CCandidateWindow::ExtractCandidateCoreText(L"3. 测试 [中文注释]"), std::wstring(L"测试 [中文注释]"), L"ExtractCandidateCoreText preserves non-ASCII trailing brackets");

        CCandidateWindow wnd;
        CHECK_EQ(wnd.GetPreeditDisplayMode() == PreeditDisplayMode::Always, true, L"Default PreeditDisplayMode is Always");

        CandidateDisplaySnapshot snap{};
        snap.context_id = 500;
        snap.context_epoch = 10;
        snap.input_generation = 20;
        snap.candidate_version = 30;
        snap.page_index = 0;
        snap.page_count = 1;
        snap.mode = CandidateWindowMode::StandardInline;
        snap.raw_input = L"dajia";
        snap.query_code = L"da'jia";
        snap.candidates = { L"1. 大家 [dw]", L"2. 打架 [dj]", L"3. 大街 [dj]" };
        snap.initial_selected_index = 0;

        // Mode 1: Always -> Preedit Header shown even in StandardInline
        wnd.Show(snap, { 120, 120 });
        HWND hWnd = wnd.GetHwnd();
        CHECK_EQ(hWnd != nullptr && IsWindowVisible(hWnd), true, L"Window visible in Always mode");
        CHECK_EQ(wnd.IsPreeditHeaderVisible(), true, L"Preedit Header visible in Always mode");
        CHECK_EQ(wnd.GetDisplayedPreeditText(), std::wstring(L"da'jia [大家]"), L"Initial displayed preedit text with query_code and preview_text");
        RECT rcHeader = wnd.GetPreeditHeaderRect();
        CHECK_EQ(rcHeader.bottom > rcHeader.top && rcHeader.right > rcHeader.left, true, L"Header rect has non-zero dimensions");

        // Live preview_text sync on keyboard selection (SetSelectedIndex)
        wnd.SetSelectedIndex(1);
        CHECK_EQ(wnd.GetSelectedIndex(), 1, L"Selected index updated to 1");
        CHECK_EQ(wnd.GetDisplayedPreeditText(), std::wstring(L"da'jia [打架]"), L"Preview text updated on keyboard selection");

        // Live preview_text sync on mouse hover
        const auto& rects = wnd.GetCandidateRects();
        CHECK_EQ(rects.size(), size_t(3), L"3 candidate rects");
        LPARAM hoverCand2 = MAKELPARAM((rects[2].left + rects[2].right) / 2, (rects[2].top + rects[2].bottom) / 2);
        SendMessageW(hWnd, WM_MOUSEMOVE, 0, hoverCand2);
        CHECK_EQ(wnd.GetSelectedIndex(), 2, L"Selected index updated to 2 on hover");
        CHECK_EQ(wnd.GetDisplayedPreeditText(), std::wstring(L"da'jia [大街]"), L"Preview text updated on mouse hover");

        // Mode 2: CompositionlessOnly -> hidden in StandardInline, shown in Compositionless
        wnd.SetPreeditDisplayMode(PreeditDisplayMode::CompositionlessOnly);
        CHECK_EQ(wnd.IsPreeditHeaderVisible(), false, L"Header hidden in StandardInline when mode is CompositionlessOnly");
        CHECK_EQ(IsWindowVisible(hWnd) != FALSE, true, L"Candidate row still visible when candidates non-empty");

        snap.mode = CandidateWindowMode::Compositionless;
        snap.initial_selected_index = 0;
        wnd.Show(snap, { 120, 120 });
        CHECK_EQ(wnd.IsPreeditHeaderVisible(), true, L"Header visible in Compositionless when mode is CompositionlessOnly");
        CHECK_EQ(wnd.GetDisplayedPreeditText(), std::wstring(L"da'jia [大家]"), L"Preview text in Compositionless mode");

        // Empty candidates with non-empty raw_input:
        // Shown in Always and CompositionlessOnly(when Compositionless), hidden in Disabled
        CandidateDisplaySnapshot emptyCandSnap = snap;
        emptyCandSnap.candidates.clear();
        emptyCandSnap.query_code.clear();
        emptyCandSnap.raw_input = L"zzzz";
        emptyCandSnap.mode = CandidateWindowMode::Compositionless;
        wnd.Show(emptyCandSnap, { 120, 120 });
        CHECK_EQ(IsWindowVisible(hWnd) != FALSE, true, L"Window stays visible with Preedit Header even when candidates are empty");
        CHECK_EQ(wnd.IsPreeditHeaderVisible(), true, L"Header visible when candidates are empty");
        CHECK_EQ(wnd.GetDisplayedPreeditText(), std::wstring(L"zzzz"), L"Header shows raw_input when candidates are empty");

        wnd.SetPreeditDisplayMode(PreeditDisplayMode::Disabled);
        wnd.Show(emptyCandSnap, { 120, 120 });
        CHECK_EQ(IsWindowVisible(hWnd) != FALSE, false, L"Window hidden when candidates empty and PreeditDisplayMode::Disabled");
        CHECK_EQ(wnd.IsPreeditHeaderVisible(), false, L"Header hidden in Disabled mode");

        // Restore Always mode and verify press-to-release mutation guards on context_epoch / input_generation / mode
        wnd.SetPreeditDisplayMode(PreeditDisplayMode::Always);
        snap.mode = CandidateWindowMode::Compositionless;
        wnd.Show(snap, { 120, 120 });

        int selectCount = 0;
        wnd.SetOnSelectCandidateSnapshot([&](const CandidateDisplaySnapshot&, int) {
            selectCount++;
        });

        const auto& rectsAfter = wnd.GetCandidateRects();
        LPARAM ptCand0 = MAKELPARAM((rectsAfter[0].left + rectsAfter[0].right) / 2, (rectsAfter[0].top + rectsAfter[0].bottom) / 2);

        // Press on candidate 0, then mutate input_generation before release -> must NOT fire callback
        SendMessageW(hWnd, WM_LBUTTONDOWN, MK_LBUTTON, ptCand0);
        CandidateDisplaySnapshot mutatedGenSnap = snap;
        mutatedGenSnap.input_generation = snap.input_generation + 1;
        wnd.Show(mutatedGenSnap, { 120, 120 });
        SendMessageW(hWnd, WM_LBUTTONUP, 0, ptCand0);
        CHECK_EQ(selectCount, 0, L"Mutation of input_generation between LButtonDown and LButtonUp must cancel click");

        // Press on candidate 0, then mutate context_epoch before release -> must NOT fire callback
        SendMessageW(hWnd, WM_LBUTTONDOWN, MK_LBUTTON, ptCand0);
        CandidateDisplaySnapshot mutatedEpochSnap = mutatedGenSnap;
        mutatedEpochSnap.context_epoch = mutatedGenSnap.context_epoch + 1;
        wnd.Show(mutatedEpochSnap, { 120, 120 });
        SendMessageW(hWnd, WM_LBUTTONUP, 0, ptCand0);
        CHECK_EQ(selectCount, 0, L"Mutation of context_epoch between LButtonDown and LButtonUp must cancel click");

        // Unmutated press + release on candidate 0 -> fires callback exactly once
        SendMessageW(hWnd, WM_LBUTTONDOWN, MK_LBUTTON, ptCand0);
        SendMessageW(hWnd, WM_LBUTTONUP, 0, ptCand0);
        CHECK_EQ(selectCount, 1, L"Unmutated press + release fires selection callback");

        wnd.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Stage 7.1b Preedit Header modes, pure preview text sync, empty-candidate header & generation/epoch press guards." << std::endl;

    // 7. Stage 7.2: Light/Dark Auto Theming, WM_SETTINGCHANGE live refresh, WorkArea clamping & Paint
    {
        CCandidateWindow::SetSystemAppsUseLightThemeOverrideForTest(1);
        CCandidateWindow wnd;
        CHECK_EQ(wnd.GetThemeMode() == ThemeMode::FollowSystem, true, L"Default ThemeMode is FollowSystem");
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Light, true, L"Effective theme is Light when AppsUseLightTheme=1");
        CHECK_EQ(wnd.GetPalette().bgColor, RGB(255, 255, 255), L"Light BgColor token");
        CHECK_EQ(wnd.GetPalette().accentBarColor, RGB(249, 115, 22), L"Light AccentBarColor token");

        CandidateDisplaySnapshot snap{};
        snap.session_id = 1;
        snap.context_id = 100;
        snap.candidate_version = 1;
        snap.page_index = 0;
        snap.page_count = 2;
        snap.raw_input = L"dajia";
        snap.query_code = L"da'jia";
        snap.candidates = { L"1. 大家", L"2. 大 [da]" };
        snap.candidate_core_texts = { L"大家", L"大" };

        wnd.Show(snap, { 120, 120 });
        HWND hWnd = wnd.GetHwnd();
        CHECK_EQ(hWnd != nullptr, true, L"Window created");

        // System switches to Dark while visible -> WM_SETTINGCHANGE refreshes immediately
        CCandidateWindow::SetSystemAppsUseLightThemeOverrideForTest(0);
        SendMessageW(hWnd, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"ImmersiveColorSet"));
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Dark, true, L"WM_SETTINGCHANGE switches effective theme to Dark");
        CHECK_EQ(wnd.GetPalette().bgColor, RGB(32, 32, 32), L"Dark BgColor token");
        CHECK_EQ(wnd.GetPalette().selectedPillBg, RGB(55, 55, 55), L"Dark SelectedPillBg token");
        CHECK_EQ(wnd.GetPalette().accentBarColor, RGB(251, 146, 60), L"Dark AccentBarColor token");

        // Trigger WM_PAINT in Dark theme
        SendMessageW(hWnd, WM_PAINT, 0, 0);

        // Hide -> system switches back to Light while hidden -> Show() re-verifies effective theme
        wnd.Hide();
        CCandidateWindow::SetSystemAppsUseLightThemeOverrideForTest(1);
        wnd.Show(snap, { 120, 120 });
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Light, true, L"Show() re-evaluates theme missed while hidden");

        // Force Dark / Force Light overrides FollowSystem
        wnd.SetThemeMode(ThemeMode::Dark);
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Dark, true, L"Forced Dark overrides system Light");
        wnd.SetThemeMode(ThemeMode::Light);
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Light, true, L"Forced Light overrides system");

        // Long query_code + long candidates + near bottom-right corner -> clamped strictly within monitor work area
        HMONITOR hMon = MonitorFromPoint({ 120, 120 }, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(hMon, &mi);

        CandidateDisplaySnapshot longSnap = snap;
        longSnap.query_code = std::wstring(180, L'a');
        longSnap.candidates = {
            L"1. " + std::wstring(80, L'中'),
            L"2. " + std::wstring(80, L'文'),
            L"3. " + std::wstring(80, L'测')
        };
        POINT edgePt = { mi.rcWork.right - 10, mi.rcWork.bottom - 10 };
        wnd.Show(longSnap, edgePt);

        RECT wndRc{};
        GetWindowRect(hWnd, &wndRc);
        CHECK_EQ(wndRc.left >= mi.rcWork.left, true, L"Window left within monitor work area");
        CHECK_EQ(wndRc.top >= mi.rcWork.top, true, L"Window top within monitor work area");
        CHECK_EQ(wndRc.right <= mi.rcWork.right, true, L"Window right clamped within monitor work area");
        CHECK_EQ(wndRc.bottom <= mi.rcWork.bottom, true, L"Window bottom clamped within monitor work area");

        // Controls remain inside window client bounds
        RECT clientRc{};
        GetClientRect(hWnd, &clientRc);
        CHECK_EQ(wnd.GetNextButtonRect().right <= clientRc.right, true, L"Paging buttons stay inside clamped window");
        CHECK_EQ(wnd.GetMoreButtonRect().right <= clientRc.right, true, L"More button stays inside clamped window");

        // 7b. Long first candidate must NOT starve subsequent candidates or overlap paging controls
        CandidateDisplaySnapshot mixedLongSnap{};
        mixedLongSnap.candidate_version = 10;
        mixedLongSnap.context_id = 1;
        mixedLongSnap.context_epoch = 1;
        mixedLongSnap.input_generation = 1;
        mixedLongSnap.page_index = 0;
        mixedLongSnap.page_count = 3;
        mixedLongSnap.query_code = L"longcand";
        mixedLongSnap.candidates = {
            L"1. " + std::wstring(120, L'长'),
            L"2. 短词",
            L"3. 备选"
        };
        int selectedViaClick = -1;
        bool pagedNextViaClick = false;
        wnd.SetOnSelectCandidateSnapshot([&](const CandidateDisplaySnapshot&, int idx) {
            selectedViaClick = idx;
        });
        wnd.SetOnPageScrollSnapshot([&](const CandidateDisplaySnapshot&, bool nextPage) {
            if (nextPage) pagedNextViaClick = true;
        });
        wnd.Show(mixedLongSnap, { 120, 120 });

        const auto& candRects = wnd.GetCandidateRects();
        CHECK_EQ(candRects.size(), static_cast<size_t>(3), L"All 3 candidate rects exist");
        RECT rcPrev = wnd.GetPrevButtonRect();
        RECT rcNext = wnd.GetNextButtonRect();
        RECT rcMore = wnd.GetMoreButtonRect();
        for (size_t i = 0; i < candRects.size(); ++i) {
            CHECK_EQ(!IsRectEmpty(&candRects[i]), true, L"Subsequent candidate after long first item has non-empty rect");
            RECT dummy{};
            CHECK_EQ(IntersectRect(&dummy, &candRects[i], &rcPrev) == 0, true, L"Candidate rect disjoint from Prev button");
            CHECK_EQ(IntersectRect(&dummy, &candRects[i], &rcNext) == 0, true, L"Candidate rect disjoint from Next button");
            CHECK_EQ(IntersectRect(&dummy, &candRects[i], &rcMore) == 0, true, L"Candidate rect disjoint from More button");
        }

        // Clicking candidate 2 (after long candidate 0) selects index 2
        POINT cand2Center = { (candRects[2].left + candRects[2].right) / 2, (candRects[2].top + candRects[2].bottom) / 2 };
        SendMessageW(hWnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(cand2Center.x, cand2Center.y));
        SendMessageW(hWnd, WM_LBUTTONUP, 0, MAKELPARAM(cand2Center.x, cand2Center.y));
        CHECK_EQ(selectedViaClick, 2, L"Candidate after long first item is clickable and commits");

        // Clicking Next paging button triggers paging, NOT candidate selection
        selectedViaClick = -1;
        POINT nextCenter = { (rcNext.left + rcNext.right) / 2, (rcNext.top + rcNext.bottom) / 2 };
        SendMessageW(hWnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(nextCenter.x, nextCenter.y));
        SendMessageW(hWnd, WM_LBUTTONUP, 0, MAKELPARAM(nextCenter.x, nextCenter.y));
        CHECK_EQ(pagedNextViaClick, true, L"Next button click triggers paging");
        CHECK_EQ(selectedViaClick, -1, L"Next button click does not trigger candidate selection");

        // 7c. WM_DPICHANGED preserves message DPI and uses suggested rect without snapping back to old m_lastShowPt DPI
        wnd.Show(snap, { 120, 120 });
        UINT initialDpi = wnd.GetCurrentDpi();
        RECT beforeDpiRc{};
        GetWindowRect(hWnd, &beforeDpiRc);
        UINT targetDpi = (initialDpi == 144) ? 192 : 144;
        RECT suggestedRc = {
            mi.rcWork.left + 280,
            mi.rcWork.top + 260,
            mi.rcWork.left + 280 + (beforeDpiRc.right - beforeDpiRc.left) * 2,
            mi.rcWork.top + 260 + (beforeDpiRc.bottom - beforeDpiRc.top) * 2
        };
        SendMessageW(hWnd, 0x02E0 /* WM_DPICHANGED */, MAKEWPARAM(targetDpi, targetDpi), reinterpret_cast<LPARAM>(&suggestedRc));
        CHECK_EQ(wnd.GetCurrentDpi(), targetDpi, L"WM_DPICHANGED preserves new DPI instead of overwriting with old anchor DPI");
        RECT afterDpiRc{};
        GetWindowRect(hWnd, &afterDpiRc);
        CHECK_EQ(afterDpiRc.left >= mi.rcWork.left && afterDpiRc.top >= mi.rcWork.top, true, L"WM_DPICHANGED window stays inside work area");
        if (targetDpi > initialDpi) {
            CHECK_EQ((afterDpiRc.bottom - afterDpiRc.top) > (beforeDpiRc.bottom - beforeDpiRc.top), true, L"Higher DPI increases scaled window height");
        }

        // Subsequent internal relayouts (SetPlugins / SetPreeditDisplayMode) must NOT revert DPI or position to old m_lastShowPt
        wnd.SetPlugins({ { 1, L"P1", L"*", L"", L"" } });
        CHECK_EQ(wnd.GetCurrentDpi(), targetDpi, L"SetPlugins after WM_DPICHANGED preserves new DPI");
        RECT afterPluginsRc{};
        GetWindowRect(hWnd, &afterPluginsRc);
        CHECK_EQ(afterPluginsRc.left, afterDpiRc.left, L"SetPlugins preserves DPI-changed X position");
        CHECK_EQ(afterPluginsRc.top, afterDpiRc.top, L"SetPlugins preserves DPI-changed Y position");

        wnd.SetPreeditDisplayMode(PreeditDisplayMode::Disabled);
        CHECK_EQ(wnd.GetCurrentDpi(), targetDpi, L"SetPreeditDisplayMode after WM_DPICHANGED preserves new DPI");
        RECT afterModeRc{};
        GetWindowRect(hWnd, &afterModeRc);
        CHECK_EQ(afterModeRc.left, afterDpiRc.left, L"SetPreeditDisplayMode preserves DPI-changed X position");
        CHECK_EQ(afterModeRc.top, afterDpiRc.top, L"SetPreeditDisplayMode preserves DPI-changed Y position");
        wnd.SetPreeditDisplayMode(PreeditDisplayMode::Always);

        CCandidateWindow::SetSystemAppsUseLightThemeOverrideForTest(-1);
        wnd.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
    }
    std::wcout << L"[PASS] Verified: Stage 7.2 Light/Dark auto theming, WM_SETTINGCHANGE refresh, DPI layout & WorkArea clamping." << std::endl;

    // 8. Stage 7.3: Non-activating "⋮" overflow menu, on-demand WH_MOUSE_LL observer, external click & hook-failure fallback
    {
        CCandidateWindow wnd;
        CandidateDisplaySnapshot snap{};
        snap.candidate_version = 1;
        snap.context_id = 1;
        snap.context_epoch = 1;
        snap.input_generation = 1;
        snap.page_index = 0;
        snap.page_count = 2;
        snap.query_code = L"ceshi";
        snap.candidates = { L"1. 测试", L"2. 菜单" };

        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Hook observer must be inactive before menu opens");
        wnd.Show(snap, { 150, 150 });
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Hook observer remains inactive while menu is closed");

        RECT rcMore = wnd.GetMoreButtonRect();
        POINT ptMoreClient = { (rcMore.left + rcMore.right) / 2, (rcMore.top + rcMore.bottom) / 2 };

        // Click ⋮ -> opens menu & starts WH_MOUSE_LL observer
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptMoreClient.x, ptMoreClient.y));
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptMoreClient.x, ptMoreClient.y));
        CHECK_EQ(wnd.IsMenuOpen(), true, L"Clicking ⋮ opens overflow menu");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), true, L"WH_MOUSE_LL observer activates when menu opens");

        HWND hMenu = wnd.GetMenuHwnd();
        CHECK_EQ(hMenu != nullptr && IsWindowVisible(hMenu) != FALSE, true, L"Menu window is visible");
        LRESULT menuAct = SendMessageW(hMenu, WM_MOUSEACTIVATE, reinterpret_cast<WPARAM>(hMenu), MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN));
        CHECK_EQ(menuAct, MA_NOACTIVATE, L"Menu WM_MOUSEACTIVATE returns MA_NOACTIVATE");
        SendMessageW(hMenu, WM_PAINT, 0, 0);

        // External click inside menu -> keeps menu open
        RECT menuScreenRc{};
        GetWindowRect(hMenu, &menuScreenRc);
        POINT insideMenuScreen = { (menuScreenRc.left + menuScreenRc.right) / 2, (menuScreenRc.top + menuScreenRc.bottom) / 2 };
        wnd.SimulateExternalClickForTest(insideMenuScreen);
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        CHECK_EQ(wnd.IsMenuOpen(), true, L"External click inside menu does not close menu");

        // External click inside ⋮ button -> must NOT double-toggle
        POINT moreScreen = ptMoreClient;
        ClientToScreen(wnd.GetHwnd(), &moreScreen);
        wnd.SimulateExternalClickForTest(moreScreen);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        CHECK_EQ(wnd.IsMenuOpen(), true, L"External click notification on ⋮ does not double-toggle menu");

        // Second click on ⋮ toggles menu closed & stops observer
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptMoreClient.x, ptMoreClient.y));
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptMoreClient.x, ptMoreClient.y));
        CHECK_EQ(wnd.IsMenuOpen(), false, L"Second click on ⋮ closes menu");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"WH_MOUSE_LL observer stops after menu closes");

        // Re-open menu, test stale generation notification is ignored, and real external click outside closes menu
        wnd.OpenMoreMenu();
        CHECK_EQ(wnd.IsMenuOpen(), true, L"Menu re-opens cleanly");
        uint32_t staleGen = wnd.GetMenuGeneration() - 1;
        if (staleGen == 0) staleGen = 9999;
        POINT outsidePt = { menuScreenRc.right + 120, menuScreenRc.bottom + 120 };
        wnd.SimulateExternalClickForTest(outsidePt, staleGen);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        CHECK_EQ(wnd.IsMenuOpen(), true, L"Stale menu_generation notification must be ignored");

        // Real-generation external click outside -> closes menu
        wnd.SimulateExternalClickForTest(outsidePt);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        CHECK_EQ(wnd.IsMenuOpen(), false, L"External click outside menu and ⋮ closes menu");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer stops after external click closes menu");

        // Theme switch while menu is open refreshes both windows without closing
        wnd.OpenMoreMenu();
        CHECK_EQ(wnd.IsMenuOpen(), true, L"Menu open for theme sync test");
        wnd.SetThemeMode(ThemeMode::Dark);
        CHECK_EQ(wnd.GetEffectiveTheme() == ThemeMode::Dark, true, L"Theme switches to Dark while menu is open");
        SendMessageW(hMenu, WM_PAINT, 0, 0);
        wnd.Hide();
        CHECK_EQ(wnd.IsMenuOpen(), false, L"Hide() closes open menu");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Hide() unregisters hook observer");

        // Hook installation failure fallback -> menu does NOT open, error recorded, fallback manager button shown & clickable
        CCandidateWindow::SetHookInstallFailureOverrideForTest(true);
        wnd.Show(snap, { 150, 150 });
        wnd.OpenMoreMenu();
        CHECK_EQ(wnd.IsMenuOpen(), false, L"Menu does not open when WH_MOUSE_LL installation fails");
        CHECK_EQ(wnd.GetLastHookInstallError() != 0, true, L"Hook installation failure records non-zero error");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer remains inactive on hook failure");
        CHECK_EQ(wnd.IsHookFallbackManagerVisible(), true, L"Fallback manager shortcut is exposed on hook failure");

        bool fallbackMgrTriggered = false;
        wnd.SetOnOpenManager([&]() { fallbackMgrTriggered = true; });
        RECT rcFallbackMgr = wnd.GetManagerButtonRect();
        CHECK_EQ(!IsRectEmpty(&rcFallbackMgr), true, L"Fallback manager button rect is non-empty");
        POINT ptFallbackMgr = { (rcFallbackMgr.left + rcFallbackMgr.right) / 2, (rcFallbackMgr.top + rcFallbackMgr.bottom) / 2 };
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptFallbackMgr.x, ptFallbackMgr.y));
        SendMessageW(wnd.GetHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptFallbackMgr.x, ptFallbackMgr.y));
        CHECK_EQ(fallbackMgrTriggered, true, L"Fallback manager shortcut still opens manager");

        CCandidateWindow::SetHookInstallFailureOverrideForTest(false);
        wnd.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer inactive after Destroy");

        // 8a-2. Module ref acquisition failure before CreateThread falls back cleanly
        CCandidateWindow wndModFail;
        wndModFail.Show(snap, { 150, 150 });
        CCandidateWindow::SetHookModuleRefFailureOverrideForTest(true);
        wndModFail.OpenMoreMenu();
        CHECK_EQ(wndModFail.IsMenuOpen(), false, L"Menu stays closed when module ref acquisition fails");
        CHECK_EQ(wndModFail.GetLastHookInstallError(), static_cast<DWORD>(ERROR_MOD_NOT_FOUND), L"Module ref failure records ERROR_MOD_NOT_FOUND");
        CHECK_EQ(wndModFail.IsHookFallbackManagerVisible(), true, L"Fallback manager shortcut exposed on module ref failure");
        CHECK_EQ(CCandidateWindow::GetLiveObserverInstanceCountForTest(), 0, L"No ObserverInstance created on module ref failure");
        CCandidateWindow::SetHookModuleRefFailureOverrideForTest(false);
        wndModFail.Destroy();

        // 8b. Delayed hook start & delayed hook exit return boundedly without blocking UI and reclaim ObserverInstance
        CCandidateWindow wndTimeout;
        wndTimeout.Show(snap, { 150, 150 });
        CCandidateWindow::SetHookWaitTimeoutOverrideForTest(40);
        CCandidateWindow::SetHookStartDelayOverrideForTest(250);
        ULONGLONG tStart = GetTickCount64();
        wndTimeout.OpenMoreMenu();
        ULONGLONG startElapsed = GetTickCount64() - tStart;
        CHECK_EQ(wndTimeout.IsMenuOpen(), false, L"Menu stays closed when hook start times out");
        CHECK_EQ(wndTimeout.GetLastHookInstallError(), static_cast<DWORD>(WAIT_TIMEOUT), L"Timeout records WAIT_TIMEOUT error");
        CHECK_EQ(startElapsed < 150, true, L"OpenMoreMenu returns boundedly on start timeout without INFINITE wait");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer is not left active after wait timeout");
        CHECK_EQ(wndTimeout.IsHookFallbackManagerVisible(), true, L"Fallback manager shortcut is exposed on start timeout");

        // Wait for delayed background thread to finish exiting and verify 0 leaked ObserverInstances
        Sleep(300);
        CHECK_EQ(CCandidateWindow::GetLiveObserverInstanceCountForTest(), 0, L"ObserverInstance reclaimed after delayed start cancellation");

        // Test delayed exit: CloseMoreMenu returns boundedly and background thread cleans up ObserverInstance
        CCandidateWindow::SetHookStartDelayOverrideForTest(0);
        CCandidateWindow::SetHookWaitTimeoutOverrideForTest(0);
        wndTimeout.OpenMoreMenu();
        CHECK_EQ(wndTimeout.IsMenuOpen(), true, L"Subsequent OpenMoreMenu succeeds cleanly after timeout recovery");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), true, L"Observer active on subsequent OpenMoreMenu");

        CCandidateWindow::SetHookWaitTimeoutOverrideForTest(40);
        CCandidateWindow::SetHookExitDelayOverrideForTest(250);
        ULONGLONG tClose = GetTickCount64();
        wndTimeout.CloseMoreMenu();
        ULONGLONG closeElapsed = GetTickCount64() - tClose;
        CHECK_EQ(wndTimeout.IsMenuOpen(), false, L"CloseMoreMenu closes menu immediately");
        CHECK_EQ(closeElapsed < 150, true, L"CloseMoreMenu returns boundedly even when hook thread exit is delayed");

        // Re-opening while still Stopping also returns boundedly without hanging INFINITE
        ULONGLONG tReopen = GetTickCount64();
        wndTimeout.OpenMoreMenu();
        ULONGLONG reopenElapsed = GetTickCount64() - tReopen;
        CHECK_EQ(reopenElapsed < 150, true, L"OpenMoreMenu while Stopping returns boundedly without INFINITE wait");

        Sleep(320);
        CCandidateWindow::SetHookExitDelayOverrideForTest(0);
        CCandidateWindow::SetHookWaitTimeoutOverrideForTest(0);
        wndTimeout.Destroy();
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer inactive after timeout window Destroy");
        CHECK_EQ(CCandidateWindow::GetLiveObserverInstanceCountForTest(), 0, L"All ObserverInstances reclaimed after delayed exit");

        // 8c. Multi-UI-thread concurrent OpenMoreMenu / CloseMoreMenu + instance reclamation
        auto workerTask = [&](int seedOffset) {
            for (int r = 0; r < 6; ++r) {
                CCandidateWindow tWnd;
                CandidateDisplaySnapshot tSnap = snap;
                tSnap.candidate_version = static_cast<uint32_t>(r + 1);
                tWnd.Show(tSnap, { 160 + seedOffset * 40, 160 });
                tWnd.OpenMoreMenu();
                MSG m{};
                while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
                tWnd.CloseMoreMenu();
                tWnd.Destroy();
            }
        };
        std::thread th1(workerTask, 0);
        std::thread th2(workerTask, 1);
        th1.join();
        th2.join();
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer cleanly stopped after multi-thread concurrent open/close");
        CHECK_EQ(CCandidateWindow::GetLiveObserverInstanceCountForTest(), 0, L"Zero leaked ObserverInstances after multi-thread open/close");

        // 8d. High-DPI many-plugins menu clamps to monitor work area and scrolls to reach bottom item
        CCandidateWindow wndScroll;
        std::vector<CandidatePluginItem> manyPlugins;
        for (uint32_t i = 1; i <= 60; ++i) {
            manyPlugins.push_back({ i, L"扩展功能_" + std::to_wstring(i), L"*", L"", L"" });
        }
        wndScroll.SetPlugins(manyPlugins);
        wndScroll.Show(snap, { 150, 150 });

        HMONITOR hMon = MonitorFromPoint({ 150, 150 }, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(hMon, &mi);
        RECT highDpiSuggested = { mi.rcWork.left + 100, mi.rcWork.top + 100, mi.rcWork.left + 400, mi.rcWork.top + 200 };
        SendMessageW(wndScroll.GetHwnd(), 0x02E0 /* WM_DPICHANGED */, MAKEWPARAM(192, 192), reinterpret_cast<LPARAM>(&highDpiSuggested));
        CHECK_EQ(wndScroll.GetCurrentDpi(), static_cast<UINT>(192), L"Menu scroll test running at 192 DPI");

        wndScroll.OpenMoreMenu();
        CHECK_EQ(wndScroll.IsMenuOpen(), true, L"Many-plugins menu opens");
        CHECK_EQ(wndScroll.IsMenuScrollable(), true, L"Many-plugins menu is scrollable at high DPI");
        RECT manyMenuRc{};
        GetWindowRect(wndScroll.GetMenuHwnd(), &manyMenuRc);
        CHECK_EQ(manyMenuRc.top >= mi.rcWork.top && manyMenuRc.bottom <= mi.rcWork.bottom, true, L"Many-plugins menu clamped inside monitor work area");
        RECT rcLastBeforeScroll = wndScroll.GetMenuPluginItemRect(59);
        CHECK_EQ(IsRectEmpty(&rcLastBeforeScroll) != FALSE, true, L"Last plugin starts scrolled out of viewport");

        int executedScrollPluginId = 0;
        wndScroll.SetOnExecutePlugin([&](const CandidatePluginItem& item) {
            executedScrollPluginId = static_cast<int>(item.id);
        });
        int maxScroll = wndScroll.GetMenuMaxScroll();
        for (int s = 0; s < maxScroll; ++s) {
            SendMessageW(wndScroll.GetMenuHwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
        }
        CHECK_EQ(wndScroll.GetMenuScrollOffset(), maxScroll, L"Mouse wheel scrolls menu to bottom");
        RECT rcLastPlugin = wndScroll.GetMenuPluginItemRect(59);
        CHECK_EQ(!IsRectEmpty(&rcLastPlugin), true, L"Last plugin is visible after scrolling to bottom");
        POINT ptLast = { (rcLastPlugin.left + rcLastPlugin.right) / 2, (rcLastPlugin.top + rcLastPlugin.bottom) / 2 };
        SendMessageW(wndScroll.GetMenuHwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(ptLast.x, ptLast.y));
        SendMessageW(wndScroll.GetMenuHwnd(), WM_LBUTTONUP, 0, MAKELPARAM(ptLast.x, ptLast.y));
        CHECK_EQ(executedScrollPluginId, 60, L"Clicking scrolled-into-view last plugin executes id=60");
        CHECK_EQ(wndScroll.IsMenuOpen(), false, L"Menu closes after clicking scrolled plugin");

        wndScroll.Destroy();
        CHECK_EQ(CCandidateWindow::GetClassRefCount(), 0, L"Destroy restores class ref to 0");
        CHECK_EQ(CCandidateWindow::IsHookObserverActive(), false, L"Observer inactive after scroll test Destroy");
    }
    std::wcout << L"[PASS] Verified: Stage 7.3 non-activating overflow menu, on-demand WH_MOUSE_LL observer & hook failure fallback." << std::endl;

    std::wcout << L"=== All Candidate Window tests PASSED! ===" << std::endl;
    return 0;
}

