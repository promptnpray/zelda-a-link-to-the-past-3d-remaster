#include "crash.h"
#include <stdio.h>
#include "types.h"
#include "variables.h"

void CrashReport_State(char *text, size_t size) {
  snprintf(text, size, "module %d.%d, %s, area 0x%x, room 0x%x, Link at %d,%d", main_module_index, submodule_index,
           player_is_indoors ? "indoors" : "outdoors", overworld_area_index, dungeon_room_index, link_x_coord, link_y_coord);
}
