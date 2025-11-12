#!/usr/bin/env python3
"""Extract a specific emoji file from assets.bin"""

import struct
import sys

def extract_emoji(assets_bin_path, emoji_filename, output_path):
    """Extract emoji file from assets.bin"""
    with open(assets_bin_path, 'rb') as f:
        data = f.read()
    
    # Read header
    total_files = struct.unpack('I', data[0:4])[0]
    mmap_table_size = total_files * 44
    data_start = 12 + mmap_table_size
    
    # Find file
    for i in range(total_files):
        offset = 12 + i * 44
        file_info = struct.unpack('32sII2H', data[offset:offset+44])
        file_name = file_info[0].rstrip(b'\x00').decode('utf-8', errors='ignore')
        file_size = file_info[1]
        file_offset = file_info[2]
        
        if file_name == emoji_filename:
            # Extract file (skip 0x5A5A prefix)
            file_start = data_start + file_offset + 2
            file_end = file_start + file_size
            file_data = data[file_start:file_end]
            
            # Write to output
            with open(output_path, 'wb') as out:
                out.write(file_data)
            
            # Check magic bytes
            magic = file_data[:4]
            print(f"Extracted: {emoji_filename}")
            print(f"Size: {file_size} bytes")
            print(f"Magic bytes: {' '.join(f'0x{b:02X}' for b in magic[:10])}")
            
            if magic[:3] == b'GIF':
                print("Format: GIF (animated)")
            elif magic[:4] == b'\x89PNG':
                print("Format: PNG (static)")
            else:
                print(f"Format: Unknown")
            
            return True
    
    print(f"File not found: {emoji_filename}")
    return False

if __name__ == "__main__":
    if len(sys.argv) < 4:
        print("Usage: python extract_emoji_file.py <assets.bin> <emoji_filename> <output_file>")
        print("Example: python extract_emoji_file.py assets.bin emoji_4b0c6b25.gif output.gif")
        sys.exit(1)
    
    assets_bin_path = sys.argv[1]
    emoji_filename = sys.argv[2]
    output_path = sys.argv[3]
    
    extract_emoji(assets_bin_path, emoji_filename, output_path)
