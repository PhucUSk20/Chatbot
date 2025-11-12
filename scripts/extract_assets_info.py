#!/usr/bin/env python3
"""Extract and display assets.bin information"""

import struct
import json
import sys

def extract_assets_info(assets_bin_path):
    """Extract information from assets.bin"""
    with open(assets_bin_path, 'rb') as f:
        data = f.read()
    
    # Read header
    total_files = struct.unpack('I', data[0:4])[0]
    stored_chksum = struct.unpack('I', data[4:8])[0]
    stored_len = struct.unpack('I', data[8:12])[0]
    
    print(f"=== Assets.bin Header ===")
    print(f"Total files: {total_files}")
    print(f"Checksum: 0x{stored_chksum:04X}")
    print(f"Data length: {stored_len} bytes ({stored_len / 1024:.2f} KB)")
    print()
    
    # Read file table
    mmap_table_size = total_files * 44
    data_start = 12 + mmap_table_size
    
    print(f"=== File List ===")
    for i in range(total_files):
        offset = 12 + i * 44
        file_info = struct.unpack('32sII2H', data[offset:offset+44])
        file_name = file_info[0].rstrip(b'\x00').decode('utf-8', errors='ignore')
        file_size = file_info[1]
        file_offset = file_info[2]
        file_width = file_info[3]
        file_height = file_info[4]
        
        print(f"{i+1:2d}. {file_name:30s} - {file_size:8d} bytes ({file_size/1024:.2f} KB)")
        if file_width > 0 or file_height > 0:
            print(f"    Dimensions: {file_width}x{file_height}")
        
        # If it's index.json, extract and display it
        if file_name == 'index.json':
            try:
                # Read index.json data (skip 0x5A5A prefix)
                index_start = data_start + file_offset + 2
                index_end = index_start + file_size
                index_data = data[index_start:index_end]
                
                # Try to parse JSON
                index_json = json.loads(index_data.decode('utf-8'))
                
                print()
                print("=== index.json Content ===")
                print(json.dumps(index_json, indent=2, ensure_ascii=False))
                print()
                
            except Exception as e:
                print(f"    Error parsing index.json: {e}")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python extract_assets_info.py <path_to_assets.bin>")
        sys.exit(1)
    
    assets_bin_path = sys.argv[1]
    extract_assets_info(assets_bin_path)
