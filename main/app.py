from flask import Flask, request, jsonify, Response, send_file
import yt_dlp
import sys
import subprocess
import shlex
import json
import re
import urllib.parse
import os
import tempfile
import threading
import time

app = Flask(__name__)

# Cache directory for converted audio files
CACHE_DIR = tempfile.gettempdir()
audio_cache = {}  # {video_id: (file_path, timestamp)}

def extract_song_name(text):
    """Trích xuất tên bài hát từ text"""
    text_lower = text.lower()
    if "phát bài" in text_lower:
        idx = text_lower.find("phát bài")
        return text[idx + len("phát bài "):].strip()
    return text.strip()

def detect_language(text):
    """Phát hiện ngôn ngữ như ESP32 client"""
    vietnamese_chars = [
        "á", "à", "ả", "ã", "ạ", "ă", "ắ", "ằ", "ẳ", "ẵ", "ặ",
        "â", "ấ", "ầ", "ẩ", "ẫ", "ậ", "đ", "é", "è", "ẻ", "ẽ", "ẹ",
        "ê", "ế", "ề", "ể", "ễ", "ệ", "í", "ì", "ỉ", "ĩ", "ị",
        "ó", "ò", "ỏ", "õ", "ọ", "ô", "ố", "ồ", "ổ", "ỗ", "ộ",
        "ơ", "ớ", "ờ", "ở", "ỡ", "ợ", "ú", "ù", "ủ", "ũ", "ụ",
        "ư", "ứ", "ừ", "ử", "ữ", "ự", "ý", "ỳ", "ỷ", "ỹ", "ỵ"
    ]
    
    for vn_char in vietnamese_chars:
        if vn_char in text:
            return "vietnamese"
    
    # Kiểm tra ký tự Trung Quốc
    for char in text:
        if ord(char) >= 0x4e00 and ord(char) <= 0x9fff:
            return "chinese"
    
    return "unknown"

def get_youtube_url_and_info(song_name, prefer_language=None):
    """Tìm video YouTube và trả về thông tin chi tiết - TỐI ƯU NHANH NHẤT"""
    import time
    start = time.time()
    
    # Giảm số lượng tìm kiếm và thêm timeout
    if prefer_language == "vietnamese":
        query = f"ytsearch1:{song_name} vietnamese OR việt"  # Chỉ lấy 1 video
    else:
        query = f"ytsearch1:{song_name}"
    
    ydl_opts = {
        'quiet': True,
        'skip_download': True,
        'format': 'bestaudio/best',
        'extract_flat': 'in_playlist',  # Tối ưu: chỉ lấy metadata cơ bản
        'default_search': 'ytsearch',
        'no_warnings': True,
        'socket_timeout': 8,  # Giảm timeout xuống 8s
        'no_check_certificate': True,  # Skip certificate check để nhanh hơn
        'extractor_args': {
            'youtube': {
                'skip': ['dash', 'hls', 'translated_subs'],  # Bỏ qua nhiều hơn
                'player_skip': ['configs', 'webpage']  # Skip player configs
            }
        }
    }
    
    try:
        with yt_dlp.YoutubeDL(ydl_opts) as ydl:
            info = ydl.extract_info(query, download=False)
            if 'entries' in info and len(info['entries']) > 0:
                elapsed = time.time() - start
                print(f"[INFO] 🔍 Found video in {elapsed:.2f}s: {info['entries'][0].get('title', 'Unknown')}")
                return info['entries'][0]
    except Exception as e:
        print(f"[ERROR] ❌ YouTube search failed: {e}")
        return None
    
    return None

@app.route('/stream_pcm', methods=['GET'])
def stream_pcm_endpoint():
    """Endpoint tương thích với ESP32 client"""
    song = request.args.get('song', '')
    artist = request.args.get('artist', '')
    prefer_language = request.args.get('prefer_language')
    
    print(f"[DEBUG] Request: song='{song}', artist='{artist}', prefer_language='{prefer_language}'")
    
    if not song:
        return jsonify({'error': 'missing song parameter'}), 400
    
    # Xây dựng search query
    search_query = song
    if artist:
        search_query = f"{artist} - {song}"
    
    print(f"[DEBUG] Search query: '{search_query}'")
    
    # Tìm video
    video_info = get_youtube_url_and_info(search_query, prefer_language)
    if not video_info:
        return jsonify({'error': 'cannot find youtube video'}), 404
    
    video_id = video_info['id']
    yt_url = f"https://www.youtube.com/watch?v={video_id}"
    
    print(f"[DEBUG] Found video: {video_info.get('title', 'Unknown')} - ID: {video_id}")
    
    # Phát hiện ngôn ngữ
    detected_lang = detect_language(song)
    
    # Xây dựng URLs - bỏ lyrics vì không cần thiết
    audio_url = f"/stream_audio?id={video_id}"
    
    # Xây dựng full URL để hiển thị
    host = request.host
    full_audio_url = f"http://{host}{audio_url}"
    
    # Trả về response giống server gốc
    response = {
        'audio_url': audio_url,
        'full_audio_url': full_audio_url,  # Thêm full URL để dễ nhìn
        'language': detected_lang,
        'title': video_info.get('title', song),
        'duration': video_info.get('duration', 0),
        'youtube_url': yt_url
    }
    
    print(f"[INFO] ✅ Stream URL: {full_audio_url}")
    print(f"[INFO] 📺 YouTube: {yt_url}")
    print(f"[DEBUG] Response: {response}")
    return jsonify(response)

@app.route('/stream_audio', methods=['GET'])
def stream_audio_endpoint():
    """Stream audio từ YouTube - FIX CHUNKED ENCODING bằng cách dùng file tạm"""
    video_id = request.args.get('id')
    if not video_id:
        return jsonify({'error': 'missing id parameter'}), 400
    
    yt_url = f"https://www.youtube.com/watch?v={video_id}"
    print(f"[INFO] 🎵 Streaming audio for: {yt_url}")
    
    try:
        # Check cache first
        cache_file = os.path.join(CACHE_DIR, f"music_{video_id}.mp3")
        
        if os.path.exists(cache_file):
            print(f"[INFO] 📦 Using cached file: {cache_file}")
            return send_file(
                cache_file,
                mimetype='audio/mpeg',
                as_attachment=False,
                download_name=f'{video_id}.mp3'
            )
        
        # Get audio URL from YouTube
        ydl_opts = {
            'quiet': True,
            'format': 'bestaudio[ext=m4a]/bestaudio[ext=webm]/bestaudio',
            'no_warnings': True,
            'socket_timeout': 10,
        }
        
        with yt_dlp.YoutubeDL(ydl_opts) as ydl:
            info = ydl.extract_info(yt_url, download=False)
            audio_url = info['url']
        
        print(f"[INFO] ⚡ Converting audio to file...")
        
        # Convert to MP3 and save to temp file
        ffmpeg_cmd = [
            'ffmpeg',
            '-y',  # Overwrite
            '-probesize', '32',
            '-analyzeduration', '0',
            '-i', audio_url,
            '-vn',
            '-acodec', 'libmp3lame',
            '-ab', '128k',
            '-ar', '44100',
            '-ac', '2',
            '-f', 'mp3',
            '-fflags', '+nobuffer',
            '-threads', '2',
            cache_file
        ]
        
        # Run ffmpeg synchronously
        result = subprocess.run(
            ffmpeg_cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=120  # 2 minute timeout
        )
        
        if result.returncode != 0:
            print(f"[ERROR] ffmpeg failed: {result.stderr.decode()}")
            return jsonify({'error': 'ffmpeg conversion failed'}), 500
        
        # Check if file was created
        if not os.path.exists(cache_file):
            print(f"[ERROR] Cache file not created: {cache_file}")
            return jsonify({'error': 'conversion failed'}), 500
        
        file_size = os.path.getsize(cache_file)
        print(f"[INFO] ✅ Converted successfully: {file_size} bytes")
        print(f"[INFO] � Sending file with Content-Length (NO CHUNKED)")
        
        # Send file with proper Content-Length header (NO chunked encoding!)
        return send_file(
            cache_file,
            mimetype='audio/mpeg',
            as_attachment=False,
            download_name=f'{video_id}.mp3',
            conditional=False  # Disable range requests for simplicity
        )
        
    except subprocess.TimeoutExpired:
        print(f"[ERROR] ❌ Conversion timeout (>120s)")
        return jsonify({'error': 'conversion timeout'}), 500
    except Exception as e:
        print(f"[ERROR] ❌ Streaming failed: {e}")
        import traceback
        traceback.print_exc()
        return jsonify({'error': str(e)}), 500


@app.route('/', methods=['GET'])
def home():
    """Health check endpoint"""
    return jsonify({
        'status': 'running',
        'message': 'Vietnamese Music Server for ESP32',
        'endpoints': ['/stream_pcm', '/stream_audio', '/command']
    })

if __name__ == '__main__':
    print("=" * 60)
    print("🎵 Vietnamese Music Server for ESP32 Xiaozhi")
    print("=" * 60)
    print(f"Server URL: http://192.168.18.89:5005")
    print(f"Endpoints:")
    print(f"  - GET /stream_pcm?song=<name>&artist=<name>&prefer_language=vietnamese")
    print(f"  - GET /stream_audio?id=<youtube_id>")
    print(f"  - GET /command?text=<text>")
    print("=" * 60)
    print("⚠️  Using Waitress (production server) to fix chunked encoding")
    print("=" * 60)
    
    # Dùng Waitress thay vì Flask dev server
    try:
        from waitress import serve
        print("✅ Starting Waitress server...")
        serve(app, host='0.0.0.0', port=5005, threads=4)
    except ImportError:
        print("⚠️  Waitress not installed, using Flask dev server (may have chunked encoding issues)")
        print("   Install with: pip install waitress")
        app.run(host='0.0.0.0', port=5005, debug=False, threaded=True)
