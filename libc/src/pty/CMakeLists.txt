add_subdirectory(linux)
add_entrypoint_object(openpty ALIAS DEPENDS .linux.openpty)
add_entrypoint_object(forkpty ALIAS DEPENDS .linux.forkpty)
add_entrypoint_object(login_tty ALIAS DEPENDS .linux.login_tty)
