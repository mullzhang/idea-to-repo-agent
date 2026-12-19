# idea

Turn a project idea into a local Git repository and open a new Codex chat with your original prompt ready to send.

```sh
idea "Build a tool that sorts research papers by topic"
```

Run `idea` without arguments to enter your idea interactively. Apple's on-device model suggests an English repository name. If the model is unavailable, you can type a name yourself.

## Edit terminal input

Type or paste your idea at the `>` prompt below the question. In terminals that support bracketed paste, you can paste multiple lines, edit them, and press Enter when ready.

| Keys | Action |
| --- | --- |
| Left / Right | Move one character |
| Ctrl+A / Ctrl+E or Home / End | Jump to the beginning or end |
| Shift+Enter | Insert a line break in the project idea |
| Up / Down | Move between lines of the idea |
| Enter | Submit the current input |

Shift+Enter requires a terminal that sends a distinct key sequence. If it submits the idea, configure Shift+Enter to send `\x1b[13;2u` (hex bytes `1b 5b 31 33 3b 32 75`). The xterm sequence `\x1b[27;2;13~` also works.

At the confirmation prompt, press Up to browse the alternatives and Down to move back toward the default. After choosing **e**, press Up to recall the suggested name for editing.

## Install

Use macOS 26 or later with the Swift command line tools, the Foundation Models SDK, Git, and a desktop app that supports [Codex deep links](https://learn.chatgpt.com/docs/reference/commands#deep-links). Enable Apple Intelligence for automatic naming.

```sh
make install
```

The executable is installed in `~/.local/bin`. Add that directory to your `PATH` if needed.

## Choose where to create repositories

By default, `idea` creates repositories under `~/Projects`. To change the parent directory, add an export to your shell startup file (for example, `~/.zshrc`) and open a new terminal.

```sh
export IDEA_ROOT="$HOME/code"
```

If you use ghq, you can set `IDEA_ROOT` to the directory for your GitHub account.

```sh
export IDEA_ROOT="$(ghq root)/github.com/$GITHUB_USER"
```

Set `GITHUB_USER` to your GitHub username before using this example. Pass `--root` to override `IDEA_ROOT` for one command.

## Create a repository

Review the proposed path. Press **Enter** to create the repository, **e** to edit the name, **r** for another suggestion, or **q** to cancel. If the path already exists, choose another name.

After confirmation, `idea` runs `git init` and opens the new directory in Codex. Review the original prompt in the composer and send it when ready. The repository stays local until you publish it.

```sh
# Choose a different parent directory for this project.
idea --root ~/experiments "Track my reading habits"

# Supply the first name suggestion.
idea --name reading-log "Track my reading habits"

# Create the repository without opening Codex.
idea --no-open "Track my reading habits"
```

## Test

Run `make test` with Python 3 installed. The tests use temporary directories and inspect the generated deep link without launching Codex.
