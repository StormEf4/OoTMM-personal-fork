add_executable(zovl zovl.c)
add_executable(zovlc zovlc.c) # Fork: Chaos Mode's module and effect packs
install(TARGETS zovl zovlc DESTINATION .)
