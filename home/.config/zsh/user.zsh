#  Startup 
# Commands to execute on startup (before the prompt is shown)
# Check if the interactive shell option is set
if [[ $- == *i* ]]; then
    # This is a good place to load graphic/ascii art, display system information, etc.
    if command -v pokego >/dev/null; then
        pokego --no-title -r 1,3,6
    elif command -v pokemon-colorscripts >/dev/null; then
        pokemon-colorscripts --no-title -r 1,3,6
    elif command -v fastfetch >/dev/null; then
        if do_render "image"; then
            # one tech quote per terminal, shown at the top of fastfetch (see ~/.local/bin/quote)
            QUOTE_INDEX=$(quote --pick 2>/dev/null) fastfetch --logo-type kitty
        fi
    fi
fi

#   Overrides 
# HYDE_ZSH_NO_PLUGINS=1 # Set to 1 to disable loading of oh-my-zsh plugins, useful if you want to use your zsh plugins system 
# unset HYDE_ZSH_PROMPT # Uncomment to unset/disable loading of prompts from HyDE and let you load your own prompts
# HYDE_ZSH_COMPINIT_CHECK=1 # Set 24 (hours) per compinit security check // lessens startup time
# HYDE_ZSH_OMZ_DEFER=1 # Set to 1 to defer loading of oh-my-zsh plugins ONLY if prompt is already loaded

if [[ ${HYDE_ZSH_NO_PLUGINS} != "1" ]]; then
    #  OMZ Plugins 
    # manually add your oh-my-zsh plugins here
    plugins=(
        "sudo"
    )
fi
# ---- own additions (8 Dec 2026): each line is only active when its tool is installed
if [[ $- == *i* ]]; then
    command -v zoxide >/dev/null && eval "$(zoxide init zsh)"          # z <part of a folder name> jumps there
    if command -v eza >/dev/null; then
        alias ls='eza --icons=auto --group-directories-first'
        alias ll='eza -lh --icons=auto --group-directories-first --git'
        alias la='eza -lha --icons=auto --group-directories-first --git'
        alias lt='eza --tree --level=2 --icons=auto'
    fi
    command -v bat >/dev/null && alias cat='bat --paging=never --style=plain'
    # fzf: Ctrl+R searches history, Ctrl+T inserts a file, Alt+C changes folder
    [ -r /usr/share/fzf/key-bindings.zsh ] && source /usr/share/fzf/key-bindings.zsh
    [ -r /usr/share/fzf/completion.zsh ] && source /usr/share/fzf/completion.zsh
fi
