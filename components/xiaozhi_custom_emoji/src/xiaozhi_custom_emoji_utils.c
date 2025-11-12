/**
 * @file xiaozhi_custom_emoji_utils.c
 * @brief Xiaozhi custom emoji utility functions
 */

#include "xiaozhi_custom_emoji.h"
#include <string.h>

// External GIF resource declarations
extern const lv_image_dsc_t music;
extern const lv_image_dsc_t green_robot;
// Emoji mapping structure
typedef struct {
    const char* name;
    const lv_image_dsc_t* gif;
} custom_emoji_map_t;

// Custom emoji mapping table
static const custom_emoji_map_t custom_emoji_maps[] = {
    {"music", &music},
    {"green_robot", &green_robot},
    {"artificial_intelligence", &artificial_intelligence},
    {NULL, NULL}  
};

const lv_image_dsc_t* xiaozhi_custom_emoji_get(const char* name) {
    if (name == NULL) {
        return NULL;
    }

    for (int i = 0; custom_emoji_maps[i].name != NULL; i++) {
        if (strcmp(custom_emoji_maps[i].name, name) == 0) {
            return custom_emoji_maps[i].gif;
        }
    }

    return NULL;  // Not found - will fallback to assets
}

int xiaozhi_custom_emoji_count(void) {
    return 1;  // "music" emoji
}
