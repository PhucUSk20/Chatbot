#!/usr/bin/env python3
"""
Optimize GIF for embedded systems
Usage: python optimize_gif.py input.gif output.gif
"""

import sys
from PIL import Image, ImageSequence

def optimize_gif(input_path, output_path, target_size=(240, 240), max_colors=64, quality=50):
    """
    Optimize GIF file for embedded use
    
    Args:
        input_path: Input GIF file path
        output_path: Output GIF file path
        target_size: Target resolution (width, height)
        max_colors: Maximum number of colors (lower = smaller file)
        quality: Quality level (1-100, lower = smaller file)
    """
    
    print(f"Opening {input_path}...")
    img = Image.open(input_path)
    
    frames = []
    durations = []
    
    print(f"Processing {img.n_frames} frames...")
    
    for i, frame in enumerate(ImageSequence.Iterator(img)):
        # Convert to RGBA first to handle transparency properly
        frame = frame.convert('RGBA')
        frame = frame.resize(target_size, Image.Resampling.LANCZOS)
        
        # Convert back to RGB (no transparency for embedded GIF)
        background = Image.new('RGB', frame.size, (255, 255, 255))
        background.paste(frame, mask=frame.split()[3])  # Use alpha channel as mask
        
        # Quantize to reduce colors
        frame = background.quantize(colors=max_colors, method=2, dither=1)
        
        frames.append(frame)
        durations.append(img.info.get('duration', 100))
        
        if (i + 1) % 10 == 0:
            print(f"  Processed {i + 1}/{img.n_frames} frames...")
    
    print(f"Saving optimized GIF to {output_path}...")
    
    # Save with optimization
    frames[0].save(
        output_path,
        save_all=True,
        append_images=frames[1:],
        duration=durations,
        loop=0,
        optimize=True,
        quality=quality
    )
    
    # Print size comparison
    import os
    input_size = os.path.getsize(input_path)
    output_size = os.path.getsize(output_path)
    
    print(f"\n✅ Optimization complete!")
    print(f"   Original size: {input_size / 1024 / 1024:.2f} MB ({input_size:,} bytes)")
    print(f"   Optimized size: {output_size / 1024:.2f} KB ({output_size:,} bytes)")
    print(f"   Compression ratio: {(1 - output_size/input_size) * 100:.1f}%")
    
    if output_size > 500 * 1024:
        print(f"\n⚠️  Warning: File is still large ({output_size / 1024:.0f} KB)")
        print(f"   Consider:")
        print(f"   - Reducing colors further (current: {max_colors})")
        print(f"   - Reducing resolution (current: {target_size})")
        print(f"   - Removing some frames")

if __name__ == '__main__':
    if len(sys.argv) < 3:
        print("Usage: python optimize_gif.py input.gif output.gif [width] [height] [colors]")
        print("Example: python optimize_gif.py music.gif music_optimized.gif 240 240 64")
        sys.exit(1)
    
    input_file = sys.argv[1]
    output_file = sys.argv[2]
    
    # Optional parameters
    width = int(sys.argv[3]) if len(sys.argv) > 3 else 240
    height = int(sys.argv[4]) if len(sys.argv) > 4 else 240
    colors = int(sys.argv[5]) if len(sys.argv) > 5 else 64
    
    optimize_gif(input_file, output_file, target_size=(width, height), max_colors=colors)
