#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <termios.h>
#include <histedit.h>
#include <string.h>

static inline char *idea_prompt(EditLine *editor) {
    char *prompt = NULL;
    el_get(editor, EL_CLIENTDATA, &prompt);
    return prompt;
}

static inline unsigned char idea_newline(EditLine *editor, int key) {
    return el_insertstr(editor, "\n") == 0 ? CC_REFRESH : CC_ERROR;
}

// Read bracketed paste as text, bypassing Enter and all other editing bindings.
static inline unsigned char idea_paste(EditLine *editor, int key) {
    static const wchar_t end[] = L"\x1b[201~";
    const size_t end_len = wcslen(end);
    size_t length = 0, capacity = 256;
    wchar_t *text = malloc(capacity * sizeof(*text));
    if (!text) return CC_EOF;

    unsigned char result = CC_EOF;
    wchar_t ch;
    while (el_wgetc(editor, &ch) == 1) {
        if (length == capacity) {
            if (capacity > SIZE_MAX / 2 / sizeof(*text)) break;
            wchar_t *larger = realloc(text, capacity * 2 * sizeof(*text));
            if (!larger) break;
            text = larger;
            capacity *= 2;
        }
        text[length++] = ch;
        if (length < end_len || wmemcmp(text + length - end_len, end, end_len)) continue;

        length -= end_len;
        size_t written = 0;
        for (size_t i = 0; i < length; i++) {
            if (text[i] == L'\r') {
                if (i + 1 < length && text[i + 1] == L'\n') i++;
                text[written++] = L'\n';
            } else if (text[i]) {
                text[written++] = text[i];
            }
        }
        text[written] = 0;
        result = !written || el_winsertstr(editor, text) == 0 ? CC_REFRESH : CC_ERROR;
        break;
    }
    free(text);
    return result;
}

// Keep history local to each prompt. Never store project ideas on disk.
static inline char *idea_read(const char *prompt, const char *previous, int menu, int multiline) {
    EditLine *editor = el_init("idea", stdin, stdout, stderr);
    if (!editor) return NULL;
    el_set(editor, EL_CLIENTDATA, (void *)prompt);
    el_set(editor, EL_PROMPT, idea_prompt);
    el_set(editor, EL_EDITOR, "emacs");
    el_set(editor, EL_SIGNAL, 1);
    // Rewrite changed text instead of shifting terminal cells across wide characters.
    const char *caps[] = {"ic", "IC", "im", "ei", "dc", "DC"};
    for (size_t i = 0; i < sizeof(caps) / sizeof(caps[0]); i++) {
        el_set(editor, EL_SETTC, caps[i], "", NULL);
    }
    el_set(editor, EL_BIND, "^[[H", "ed-move-to-beg", NULL);
    el_set(editor, EL_BIND, "^[[F", "ed-move-to-end", NULL);
    el_set(editor, EL_BIND, "^[OH", "ed-move-to-beg", NULL);
    el_set(editor, EL_BIND, "^[OF", "ed-move-to-end", NULL);
    el_set(editor, EL_BIND, "^[[3~", "ed-delete-next-char", NULL);

    if (multiline) {
        el_set(editor, EL_ADDFN, "idea-paste", "Paste project text", idea_paste);
        el_set(editor, EL_BIND, "^[[200~", "idea-paste", NULL);
        el_set(editor, EL_BIND, "^[[A", "ed-prev-line", NULL);
        el_set(editor, EL_BIND, "^[[B", "ed-next-line", NULL);
        el_set(editor, EL_BIND, "^[OA", "ed-prev-line", NULL);
        el_set(editor, EL_BIND, "^[OB", "ed-next-line", NULL);
        el_set(editor, EL_ADDFN, "idea-newline", "Insert a newline", idea_newline);
        el_set(editor, EL_BIND, "^[[13;2u", "idea-newline", NULL);
        el_set(editor, EL_BIND, "^[[27;2;13~", "idea-newline", NULL);
    }

    History *entries = history_init();
    if (entries) {
        HistEvent event;
        history(entries, &event, H_SETSIZE, 4);
        if (menu) {
            history(entries, &event, H_ENTER, "q");
            history(entries, &event, H_ENTER, "r");
            history(entries, &event, H_ENTER, "e");
        } else if (previous) {
            history(entries, &event, H_ENTER, previous);
        }
        el_set(editor, EL_HIST, history, entries);
    }

    int count = 0;
    if (multiline) {
        // Preserve CRLF until the paste handler can normalize it.
        el_set(editor, EL_PREP_TERM, 1);
        struct termios mode;
        if (tcgetattr(fileno(stdin), &mode) == 0) {
            mode.c_iflag &= ~(INLCR | ICRNL);
            tcsetattr(fileno(stdin), TCSANOW, &mode);
        }
        fputs("\033[?2004h", stdout);
        fflush(stdout);
    }
    const char *line = el_gets(editor, &count);
    if (multiline) {
        fputs("\033[?2004l", stdout);
        fflush(stdout);
    }
    char *result = line && count > 0 ? strdup(line) : NULL;
    el_end(editor);
    if (entries) history_end(entries);
    return result;
}
