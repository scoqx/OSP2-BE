# Names of the HUD configs that come in the pk3, one a line: the SuperHUD editor does
# not write over them (be_ui/screens/beui_shud_edit.c).
#   cmake -DHUD_DIR=<assets>/hud -DOUT=<file> -P hud_list.cmake

file(GLOB HUDS RELATIVE ${HUD_DIR} ${HUD_DIR}/*.cfg)
list(SORT HUDS)

set(LIST "")
foreach(HUD ${HUDS})
  string(REGEX REPLACE "\\.[cC][fF][gG]$" "" NAME "${HUD}")
  string(APPEND LIST "${NAME}\n")
endforeach()

file(WRITE ${OUT} "${LIST}")
