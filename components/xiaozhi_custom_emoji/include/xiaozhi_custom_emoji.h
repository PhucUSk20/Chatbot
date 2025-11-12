/**
 * @file xiaozhi_custom_emoji.h
 * @brief Xiaozhi custom emoji GIF resources
 * 
 * This component provides custom animated emoji GIFs for Xiaozhi robot
 */

#pragma once

#ifdef __has_include
    #if __has_include("lvgl.h")
        #ifndef LV_LVGL_H_INCLUDE_SIMPLE
            #define LV_LVGL_H_INCLUDE_SIMPLE
        #endif
    #endif
#endif

#if defined(LV_LVGL_H_INCLUDE_SIMPLE)
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Custom emoji GIF declarations
 * 
 * These GIF resources can be used directly with LVGL gif components
 */

// Music GIF - animated emoji for music playback
LV_IMAGE_DECLARE(music);

// Green Robot GIF - animated emoji for standby state
LV_IMAGE_DECLARE(green_robot);

// Artificial Intelligence GIF - animated emoji for speaking state
LV_IMAGE_DECLARE(artificial_intelligence);

/**
 * @brief Get custom emoji by name
 * @param name Emoji name (e.g., "music")
 * @return Image descriptor pointer, or NULL if not found
 */
const lv_image_dsc_t* xiaozhi_custom_emoji_get(const char* name);

/**
 * @brief Get the number of custom emojis available
 * @return Number of custom emojis
 */
int xiaozhi_custom_emoji_count(void);

#ifdef __cplusplus
}
#endif
