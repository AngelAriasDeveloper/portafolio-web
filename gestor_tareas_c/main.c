#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <wchar.h>

#define ID_INPUT 101
#define ID_ADD 102
#define ID_REMOVE 103
#define ID_CLEAR_DONE 104
#define MAX_TASKS 128
#define ROW_HEIGHT 54

typedef struct { wchar_t text[256]; BOOL done; } Task;

static HWND g_input;
static HFONT g_body_font, g_small_font, g_heading_font;
static HBRUSH g_input_brush;
static Task g_tasks[MAX_TASKS];
static int g_task_count, g_selected = -1, g_scroll;
static RECT g_input_box, g_list_card, g_add_rect;
static wchar_t g_tasks_path[MAX_PATH], g_temp_path[MAX_PATH];
static COLORREF C_BG = RGB(247, 248, 250);
static COLORREF C_WHITE = RGB(255, 255, 255);
static COLORREF C_TEXT = RGB(30, 41, 59);
static COLORREF C_MUTED = RGB(116, 126, 145);
static COLORREF C_BORDER = RGB(232, 235, 240);
static COLORREF C_ACCENT = RGB(84, 101, 231);
static COLORREF C_ACCENT_SOFT = RGB(239, 241, 255);

static void rounded_box(HDC dc, RECT r, int radius, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, old_brush); SelectObject(dc, old_pen);
    DeleteObject(brush); DeleteObject(pen);
}

static void draw_label(HDC dc, const wchar_t *text, RECT r, HFONT font,
                       COLORREF color, UINT flags) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &r, flags | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}

static int visible_rows(const RECT *card) {
    int height = card->bottom - card->top - 78;
    int rows = height > 0 ? height / ROW_HEIGHT : 0;
    return rows > 0 ? rows : 1;
}

static BOOL prepare_storage(BOOL create_folder) {
    wchar_t root[MAX_PATH], folder[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return FALSE;
    int written = swprintf(folder, MAX_PATH, L"%ls\\Enfoque", root);
    if (written < 0 || written >= MAX_PATH) return FALSE;
    if (create_folder && !CreateDirectoryW(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return FALSE;
    written = swprintf(g_tasks_path, MAX_PATH, L"%ls\\tareas.tsv", folder);
    if (written < 0 || written >= MAX_PATH) return FALSE;
    written = swprintf(g_temp_path, MAX_PATH, L"%ls\\tareas.tmp", folder);
    return written >= 0 && written < MAX_PATH;
}

static BOOL write_all(HANDLE file, const void *data, DWORD size) {
    const BYTE *cursor = (const BYTE *)data;
    while (size > 0) {
        DWORD written = 0;
        if (!WriteFile(file, cursor, size, &written, NULL) || written == 0) return FALSE;
        cursor += written;
        size -= written;
    }
    return TRUE;
}

static BOOL save_tasks(void) {
    if (!prepare_storage(TRUE)) return FALSE;
    HANDLE file = CreateFileW(g_temp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ok = TRUE;
    for (int i = 0; i < g_task_count && ok; ++i) {
        char prefix[4] = {'1', '\t', g_tasks[i].done ? '1' : '0', '\t'};
        char utf8[1024];
        int bytes = WideCharToMultiByte(CP_UTF8, 0, g_tasks[i].text, -1,
                                        utf8, sizeof(utf8), NULL, NULL);
        if (bytes <= 0) { ok = FALSE; break; }
        static const char newline[] = "\r\n";
        ok = write_all(file, prefix, sizeof(prefix)) &&
             write_all(file, utf8, (DWORD)(bytes - 1)) &&
             write_all(file, newline, sizeof(newline) - 1);
    }
    if (ok) ok = FlushFileBuffers(file);
    CloseHandle(file);
    if (ok) ok = MoveFileExW(g_temp_path, g_tasks_path,
                              MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(g_temp_path);
    return ok;
}

static void load_tasks(void) {
    if (!prepare_storage(FALSE)) return;
    HANDLE file = CreateFileW(g_tasks_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 1024 * 1024) {
        CloseHandle(file);
        return;
    }
    DWORD bytes = (DWORD)size.QuadPart;
    char *utf8 = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bytes + 1);
    if (!utf8) { CloseHandle(file); return; }
    DWORD total = 0;
    BOOL ok = TRUE;
    while (total < bytes) {
        DWORD received = 0;
        if (!ReadFile(file, utf8 + total, bytes - total, &received, NULL) || received == 0) {
            ok = FALSE;
            break;
        }
        total += received;
    }
    CloseHandle(file);
    if (!ok) { HeapFree(GetProcessHeap(), 0, utf8); return; }
    utf8[bytes] = '\0';
    int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, (int)bytes, NULL, 0);
    if (chars <= 0) { HeapFree(GetProcessHeap(), 0, utf8); return; }
    wchar_t *contents = (wchar_t *)HeapAlloc(GetProcessHeap(), 0,
                                             ((SIZE_T)chars + 1) * sizeof(wchar_t));
    if (!contents) { HeapFree(GetProcessHeap(), 0, utf8); return; }
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, (int)bytes, contents, chars);
    contents[chars] = L'\0';
    HeapFree(GetProcessHeap(), 0, utf8);

    wchar_t *line = contents;
    while (*line && g_task_count < MAX_TASKS) {
        wchar_t *end = wcschr(line, L'\n');
        if (end) *end = L'\0';
        size_t line_length = wcslen(line);
        if (line_length && line[line_length - 1] == L'\r') line[--line_length] = L'\0';
        if (line_length > 4 && line[0] == L'1' && line[1] == L'\t' &&
            (line[2] == L'0' || line[2] == L'1') && line[3] == L'\t') {
            Task *task = &g_tasks[g_task_count++];
            wcsncpy(task->text, line + 4, 255);
            task->text[255] = L'\0';
            task->done = line[2] == L'1';
        }
        if (!end) break;
        line = end + 1;
    }
    HeapFree(GetProcessHeap(), 0, contents);
}

static void warn_save_failure(HWND window) {
    MessageBoxW(window,
        L"No se pudieron guardar las tareas. Comprueba el espacio disponible y los permisos de tu carpeta de usuario.",
        L"No se guardaron los cambios", MB_OK | MB_ICONWARNING);
}

static void update_buttons(void) {
    EnableWindow(GetDlgItem(GetParent(g_input), ID_REMOVE), g_selected >= 0);
    InvalidateRect(GetParent(g_input), NULL, FALSE);
}

static void layout(HWND window) {
    RECT client;
    GetClientRect(window, &client);
    int width = client.right;
    int height = client.bottom;
    int content_width = width - 96;
    if (content_width > 760) content_width = 760;
    if (content_width < 420) content_width = 420;
    int x = (width - content_width) / 2;
    g_input_box = (RECT){x, 144, x + content_width, 198};
    g_list_card = (RECT){x, 218, x + content_width, height - 98};
    g_add_rect = (RECT){x + content_width - 118, 151, x + content_width - 10, 191};
    MoveWindow(g_input, x + 18, 157, content_width - 154, 28, TRUE);
    MoveWindow(GetDlgItem(window, ID_ADD), g_add_rect.left, g_add_rect.top,
               g_add_rect.right - g_add_rect.left, g_add_rect.bottom - g_add_rect.top, TRUE);
    MoveWindow(GetDlgItem(window, ID_REMOVE), x, height - 68, 152, 38, TRUE);
    MoveWindow(GetDlgItem(window, ID_CLEAR_DONE), x + 164, height - 68, 180, 38, TRUE);
    int max_scroll = g_task_count - visible_rows(&g_list_card);
    if (max_scroll < 0) max_scroll = 0;
    if (g_scroll > max_scroll) g_scroll = max_scroll;
}

static void add_task(HWND window) {
    wchar_t text[256];
    GetWindowTextW(g_input, text, 256);
    wchar_t *start = text;
    while (*start == L' ' || *start == L'\t') ++start;
    size_t length = wcslen(start);
    while (length > 0 && (start[length - 1] == L' ' || start[length - 1] == L'\t'))
        start[--length] = L'\0';
    if (length == 0) { SetFocus(g_input); return; }
    if (g_task_count >= MAX_TASKS) {
        MessageBoxW(window, L"La lista ya llegó al máximo de 128 tareas.", L"Enfoque", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wcsncpy(g_tasks[g_task_count].text, start, 255);
    g_tasks[g_task_count].text[255] = L'\0';
    g_tasks[g_task_count].done = FALSE;
    ++g_task_count;
    g_scroll = g_task_count - visible_rows(&g_list_card);
    if (g_scroll < 0) g_scroll = 0;
    g_selected = -1;
    SetWindowTextW(g_input, L"");
    SetFocus(g_input);
    layout(window);
    update_buttons();
    if (!save_tasks()) warn_save_failure(window);
}

static void remove_selected(HWND window) {
    if (g_selected < 0 || g_selected >= g_task_count) return;
    for (int i = g_selected; i + 1 < g_task_count; ++i) g_tasks[i] = g_tasks[i + 1];
    --g_task_count;
    g_selected = -1;
    layout(window);
    update_buttons();
    if (!save_tasks()) warn_save_failure(window);
}

static void clear_completed(HWND window) {
    int write = 0;
    for (int read = 0; read < g_task_count; ++read) {
        if (!g_tasks[read].done) g_tasks[write++] = g_tasks[read];
    }
    g_task_count = write;
    g_selected = -1;
    layout(window);
    update_buttons();
    if (!save_tasks()) warn_save_failure(window);
}

static LRESULT CALLBACK input_proc(HWND control, UINT message, WPARAM wp, LPARAM lp,
                                   UINT_PTR subclass_id, DWORD_PTR reference) {
    (void)subclass_id; (void)reference;
    if (message == WM_KEYDOWN && wp == VK_RETURN) {
        add_task(GetParent(control));
        return 0;
    }
    return DefSubclassProc(control, message, wp, lp);
}

static void paint_button(const DRAWITEMSTRUCT *item) {
    BOOL primary = item->CtlID == ID_ADD;
    BOOL disabled = (item->itemState & ODS_DISABLED) != 0;
    COLORREF fill = primary ? (disabled ? RGB(180, 187, 226) : C_ACCENT) : C_WHITE;
    COLORREF border = primary ? fill : C_BORDER;
    COLORREF text = primary ? C_WHITE : (disabled ? RGB(180, 185, 194) : C_MUTED);
    RECT r = item->rcItem;
    rounded_box(item->hDC, r, 12, fill, border);
    draw_label(item->hDC, primary ? L"Agregar" :
               (item->CtlID == ID_REMOVE ? L"Eliminar tarea" : L"Limpiar completadas"),
               r, g_small_font, text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void paint(HWND window, HDC dc) {
    RECT client; GetClientRect(window, &client);
    HBRUSH bg = CreateSolidBrush(C_BG);
    FillRect(dc, &client, bg);
    DeleteObject(bg);

    int width = client.right;
    int content_width = width - 96;
    if (content_width > 760) content_width = 760;
    if (content_width < 420) content_width = 420;
    int x = (width - content_width) / 2;

    RECT mark = {x, 43, x + 34, 77};
    rounded_box(dc, mark, 12, C_ACCENT, C_ACCENT);
    RECT check = {mark.left + 8, mark.top + 9, mark.right - 7, mark.bottom - 8};
    HPEN white_pen = CreatePen(PS_SOLID, 2, C_WHITE);
    HGDIOBJ old_pen = SelectObject(dc, white_pen);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    MoveToEx(dc, check.left, check.top + 7, NULL);
    LineTo(dc, check.left + 5, check.top + 12);
    LineTo(dc, check.left + 15, check.top + 1);
    SelectObject(dc, old_pen); SelectObject(dc, old_brush); DeleteObject(white_pen);

    RECT brand = {x + 46, 43, x + content_width, 80};
    draw_label(dc, L"Enfoque", brand, g_heading_font, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT strap = {x, 94, x + content_width, 123};
    draw_label(dc, L"Un espacio claro para avanzar a tu ritmo.", strap, g_body_font, C_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    rounded_box(dc, g_input_box, 14, C_WHITE, C_BORDER);
    rounded_box(dc, g_list_card, 16, C_WHITE, C_BORDER);

    RECT section = {x + 22, 229, x + 400, 261};
    draw_label(dc, L"Tu lista", section, g_heading_font, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int pending = 0, completed = 0;
    for (int i = 0; i < g_task_count; ++i) {
        if (g_tasks[i].done) ++completed; else ++pending;
    }
    wchar_t count_text[120];
    swprintf(count_text, 120, L"%d pendientes   ·   %d completadas", pending, completed);
    RECT count = {x + 22, 264, x + content_width - 22, 288};
    draw_label(dc, count_text, count, g_small_font, C_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int first_y = g_list_card.top + 76;
    int rows = visible_rows(&g_list_card);
    if (g_task_count == 0) {
        RECT empty = {x + 24, first_y + 36, x + content_width - 24, first_y + 80};
        draw_label(dc, L"Todo empieza con una sola tarea.", empty, g_body_font, C_MUTED,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    for (int visible = 0; visible < rows; ++visible) {
        int index = g_scroll + visible;
        if (index >= g_task_count) break;
        int y = first_y + visible * ROW_HEIGHT;
        RECT row = {x + 10, y, x + content_width - 10, y + ROW_HEIGHT};
        if (index == g_selected) {
            RECT selected = {row.left + 5, row.top + 3, row.right - 5, row.bottom - 3};
            rounded_box(dc, selected, 9, C_ACCENT_SOFT, C_ACCENT_SOFT);
        }
        int cx = x + 32, cy = y + ROW_HEIGHT / 2;
        RECT circle = {cx, cy - 9, cx + 18, cy + 9};
        COLORREF circle_color = g_tasks[index].done ? C_ACCENT : C_WHITE;
        COLORREF circle_border = g_tasks[index].done ? C_ACCENT : RGB(196, 203, 215);
        rounded_box(dc, circle, 9, circle_color, circle_border);
        if (g_tasks[index].done) {
            HPEN p = CreatePen(PS_SOLID, 2, C_WHITE);
            HGDIOBJ old = SelectObject(dc, p);
            MoveToEx(dc, cx + 4, cy, NULL); LineTo(dc, cx + 7, cy + 3); LineTo(dc, cx + 13, cy - 4);
            SelectObject(dc, old); DeleteObject(p);
        }
        RECT label = {x + 62, y + 5, x + content_width - 30, y + ROW_HEIGHT - 5};
        COLORREF color = g_tasks[index].done ? RGB(157, 165, 178) : C_TEXT;
        draw_label(dc, g_tasks[index].text, label, g_body_font, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (visible + 1 < rows && index + 1 < g_task_count) {
            HPEN line = CreatePen(PS_SOLID, 1, C_BORDER);
            HGDIOBJ old = SelectObject(dc, line);
            MoveToEx(dc, x + 62, y + ROW_HEIGHT, NULL); LineTo(dc, x + content_width - 24, y + ROW_HEIGHT);
            SelectObject(dc, old); DeleteObject(line);
        }
    }

    if (g_task_count > rows) {
        wchar_t scroll_text[80];
        swprintf(scroll_text, 80, L"%d–%d de %d  ·  usa la rueda para desplazarte",
                 g_scroll + 1, (g_scroll + rows < g_task_count ? g_scroll + rows : g_task_count), g_task_count);
        RECT hint = {x + content_width - 420, client.bottom - 30, x + content_width, client.bottom - 9};
        draw_label(dc, scroll_text, hint, g_small_font, C_MUTED, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    (void)window;
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_CREATE: {
        g_body_font = CreateFontW(17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_small_font = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_heading_font = CreateFontW(25, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_input_brush = CreateSolidBrush(C_WHITE);

        g_input = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            0, 0, 0, 0, window, (HMENU)(INT_PTR)ID_INPUT, GetModuleHandleW(NULL), NULL);
        SetWindowSubclass(g_input, input_proc, 0, 0);
        SendMessageW(g_input, EM_SETCUEBANNER, TRUE, (LPARAM)L"Escribe una tarea y pulsa Enter");
        SendMessageW(g_input, WM_SETFONT, (WPARAM)g_body_font, TRUE);

        HWND add = CreateWindowExW(0, L"BUTTON", L"Agregar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 0, 0, window, (HMENU)(INT_PTR)ID_ADD, GetModuleHandleW(NULL), NULL);
        HWND remove = CreateWindowExW(0, L"BUTTON", L"Eliminar tarea", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 0, 0, window, (HMENU)(INT_PTR)ID_REMOVE, GetModuleHandleW(NULL), NULL);
        HWND clear = CreateWindowExW(0, L"BUTTON", L"Limpiar completadas", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 0, 0, window, (HMENU)(INT_PTR)ID_CLEAR_DONE, GetModuleHandleW(NULL), NULL);
        (void)add; (void)remove; (void)clear;
        layout(window);
        EnableWindow(GetDlgItem(window, ID_REMOVE), FALSE);
        return 0;
    }
    case WM_SIZE:
        layout(window);
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *info = (MINMAXINFO *)lp;
        info->ptMinTrackSize.x = 580;
        info->ptMinTrackSize.y = 590;
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_ADD: if (HIWORD(wp) == BN_CLICKED) add_task(window); return 0;
        case ID_REMOVE: if (HIWORD(wp) == BN_CLICKED) remove_selected(window); return 0;
        case ID_CLEAR_DONE: if (HIWORD(wp) == BN_CLICKED) clear_completed(window); return 0;
        }
        break;
    case WM_DRAWITEM:
        paint_button((DRAWITEMSTRUCT *)lp);
        return TRUE;
    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
        int first_y = g_list_card.top + 76;
        int rows = visible_rows(&g_list_card);
        if (mx >= g_list_card.left && mx < g_list_card.right && my >= first_y &&
            my < first_y + rows * ROW_HEIGHT) {
            int index = g_scroll + (my - first_y) / ROW_HEIGHT;
            if (index >= 0 && index < g_task_count) {
                g_selected = index;
                if (mx < g_list_card.left + 58) g_tasks[index].done = !g_tasks[index].done;
                update_buttons();
                if (!save_tasks()) warn_save_failure(window);
                SetFocus(window);
            }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int max_scroll = g_task_count - visible_rows(&g_list_card);
        if (max_scroll < 0) max_scroll = 0;
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        g_scroll -= delta / WHEEL_DELTA;
        if (g_scroll < 0) g_scroll = 0;
        if (g_scroll > max_scroll) g_scroll = max_scroll;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TEXT);
        SetBkColor((HDC)wp, C_WHITE);
        return (LRESULT)g_input_brush;
    case WM_ERASEBKGND:
        return 1;
    case WM_CLOSE:
        if (!save_tasks()) {
            int choice = MessageBoxW(window,
                L"No se pudieron guardar las tareas. La aplicación seguirá abierta para que puedas intentarlo de nuevo.",
                L"No se guardaron las tareas", MB_RETRYCANCEL | MB_ICONWARNING);
            if (choice == IDRETRY) SendMessageW(window, WM_CLOSE, 0, 0);
            return 0;
        }
        DestroyWindow(window);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        paint(window, dc);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_DESTROY:
        DeleteObject(g_body_font); DeleteObject(g_small_font);
        DeleteObject(g_heading_font);
        DeleteObject(g_input_brush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show) {
    (void)previous; (void)command_line;
    load_tasks();
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"EnfoqueWindow";
    if (!RegisterClassExW(&wc)) return 1;
    HWND window = CreateWindowExW(0, wc.lpszClassName, L"Enfoque | Lista de tareas",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 900, 760,
        NULL, NULL, instance, NULL);
    if (!window) return 1;
    ShowWindow(window, show);
    UpdateWindow(window);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
