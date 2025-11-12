#!/usr/bin/env python3
"""
Script để convert GIF file thành LVGL C array format
Sử dụng: python convert_gif_to_c.py music.gif music.c
"""

import sys
import os

def convert_gif_to_c(gif_path, output_path):
    """Convert GIF file to LVGL C array format"""
    
    # Đọc file GIF
    with open(gif_path, 'rb') as f:
        gif_data = f.read()
    
    # Lấy tên file (không có extension)
    base_name = os.path.splitext(os.path.basename(gif_path))[0]
    
    # Tạo C code header
    c_code = f'''#ifdef __has_include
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


#ifndef LV_ATTRIBUTE_MEM_ALIGN
#define LV_ATTRIBUTE_MEM_ALIGN
#endif

#ifndef LV_ATTRIBUTE_IMG_{base_name.upper()}
#define LV_ATTRIBUTE_IMG_{base_name.upper()}
#endif

const LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST LV_ATTRIBUTE_IMG_{base_name.upper()} uint8_t {base_name}_map[] = {{
'''
    
    # Convert bytes to hex array
    hex_array = []
    for i in range(0, len(gif_data), 13):
        chunk = gif_data[i:i+13]
        hex_values = ', '.join(f'0x{b:02x}' for b in chunk)
        hex_array.append(f'    {hex_values},')
    
    c_code += '\n'.join(hex_array)
    c_code += '\n};\n\n'
    
    # Add image descriptor
    c_code += f'''const lv_image_dsc_t {base_name} = {{
    .header = {{
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RAW,
        .flags = 0,
        .w = 240,
        .h = 240,
        .stride = 0,
    }},
    .data_size = sizeof({base_name}_map),
    .data = {base_name}_map,
}};
'''
    
    # Ghi ra file
    with open(output_path, 'w', encoding='utf-8') as f:
        f.write(c_code)
    
    print(f"✅ Converted {gif_path} -> {output_path}")
    print(f"   Size: {len(gif_data)} bytes")
    print(f"   Array name: {base_name}_map")
    print(f"   Image descriptor: {base_name}")

if __name__ == '__main__':
    if len(sys.argv) != 3:
        print("Usage: python convert_gif_to_c.py <input.gif> <output.c>")
        print("Example: python convert_gif_to_c.py music.gif music.c")
        sys.exit(1)
    
    gif_path = sys.argv[1]
    output_path = sys.argv[2]
    
    if not os.path.exists(gif_path):
        print(f"❌ Error: File not found: {gif_path}")
        sys.exit(1)
    
    convert_gif_to_c(gif_path, output_path)
