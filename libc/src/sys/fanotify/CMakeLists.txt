add_subdirectory(linux)
add_entrypoint_object(fanotify_init ALIAS DEPENDS .linux.fanotify_init)
add_entrypoint_object(fanotify_mark ALIAS DEPENDS .linux.fanotify_mark)
