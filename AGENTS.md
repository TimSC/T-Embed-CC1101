# AGENTS.md

## Git

The user manages git themselves. Do not run state-changing git commands
(`add`, `commit`, `push`, `pull`, `checkout`, `restore`, `reset`, `stash`,
`tag`, `merge`, `rebase`, etc.) unless explicitly asked. Read-only inspection
(`status`, `log`, `show`, `diff`, `blame`) is fine. Only stage or commit files
when the user asks for it.