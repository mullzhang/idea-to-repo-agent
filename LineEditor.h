#pragma once

#include <stdio.h>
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
    const char *line = el_gets(editor, &count);
    char *result = line && count > 0 ? strdup(line) : NULL;
    el_end(editor);
    if (entries) history_end(entries);
    return result;
}
