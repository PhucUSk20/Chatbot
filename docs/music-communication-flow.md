# Phân tích luồng giao tiếp ESP32 ↔ Server khi phát nhạc

## Tổng quan kiến trúc

```
Người dùng nói: "Phát bài [Tên bài hát]"
         ↓
    [ESP32 Client]
         ↓
    HTTP Request
         ↓
  [Flask Server (app.py)]
         ↓
    [YouTube + FFmpeg]
         ↓
    MP3 Stream
         ↓
    [ESP32 Decoder & Playback]
```

---

## Chi tiết luồng giao tiếp

### **BƯỚC 1: ESP32 Client gửi yêu cầu đầu tiên** 

**File:** `esp32_music.cc` → Hàm `Download()`

**Dòng 317-333:**
```cpp
bool Esp32Music::Download(const std::string& song_name, const std::string& artist_name) {
    // 1. Phát hiện ngôn ngữ (Vietnamese/Chinese/Unknown)
    std::string detected_lang = DetectLanguage(song_name);
    
    // 2. Xây dựng HTTP request
    std::string base_url = "http://192.168.18.89:5005";
    std::string query_params = "song=" + url_encode(song_name) + 
                               "&artist=" + url_encode(artist_name);
    
    // 3. Nếu là tiếng Việt, thêm tham số ưu tiên
    if (detected_lang == "vietnamese") {
        query_params += "&prefer_language=vietnamese&language_priority=vi,zh";
    }
    
    // 4. URL cuối cùng
    std::string full_url = base_url + "/stream_pcm?" + query_params;
}
```

**HTTP Request gửi đi:**
```http
GET /stream_pcm?song=L%C3%A1%20Th%C3%B9&artist=&prefer_language=vietnamese&language_priority=vi,zh HTTP/1.1
Host: 192.168.18.89:5005
User-Agent: ESP32-Music-Vietnamese/1.0
Accept: application/json
Accept-Language: vi-VN,vi;q=0.9,en;q=0.8
X-MAC-Address: AA:BB:CC:DD:EE:FF
X-Chip-ID: AABBCCDDEEFF
X-Timestamp: 1730000000
X-Dynamic-Key: A1B2C3D4E5F6...
```

**Mục đích:** Lấy metadata (audio_url, lyric_url) của bài hát

---

### **BƯỚC 2: Server xử lý và tìm kiếm YouTube**

**File:** `app.py` → Hàm `stream_pcm_endpoint()`

**Dòng 76-121:**
```python
@app.route('/stream_pcm', methods=['GET'])
def stream_pcm_endpoint():
    # 1. Nhận tham số
    song = request.args.get('song', '')  # "Lá Thù"
    artist = request.args.get('artist', '')
    prefer_language = request.args.get('prefer_language')  # "vietnamese"
    
    # 2. Xây dựng search query
    search_query = f"{artist} - {song}" if artist else song
    
    # 3. Tìm kiếm trên YouTube bằng yt-dlp
    video_info = get_youtube_url_and_info(search_query, prefer_language)
    # → yt-dlp tìm: "ytsearch1:Lá Thù vietnamese OR việt"
    
    # 4. Trả về JSON response
    return jsonify({
        'audio_url': f"/stream_audio?id={video_id}",
        'lyric_url': f"/lyrics?song={song}&artist={artist}",
        'language': 'vietnamese',
        'title': 'Lá Thù - Official MV',
        'duration': 240,
        'youtube_url': 'https://www.youtube.com/watch?v=ABC123'
    })
```

**Response trả về ESP32:**
```json
{
  "audio_url": "/stream_audio?id=ABC123",
  "lyric_url": "/lyrics?song=L%C3%A1%20Th%C3%B9&artist=",
  "language": "vietnamese",
  "title": "Lá Thù - Official MV",
  "duration": 240,
  "youtube_url": "https://www.youtube.com/watch?v=ABC123"
}
```

---

### **BƯỚC 3: ESP32 parse JSON và bắt đầu streaming**

**File:** `esp32_music.cc` → Hàm `Download()`

**Dòng 357-386:**
```cpp
// Parse JSON response
cJSON* response_json = cJSON_Parse(last_downloaded_data_.c_str());

// Lấy audio_url
cJSON* audio_url = cJSON_GetObjectItem(response_json, "audio_url");
if (cJSON_IsString(audio_url)) {
    std::string audio_path = audio_url->valuestring;  // "/stream_audio?id=ABC123"
    
    // Xây dựng URL đầy đủ
    current_music_url_ = base_url + audio_path;
    // → "http://192.168.18.89:5005/stream_audio?id=ABC123"
    
    // Bắt đầu streaming
    StartStreaming(current_music_url_);
}

// Lấy lyric_url (nếu có)
cJSON* lyric_url = cJSON_GetObjectItem(response_json, "lyric_url");
if (cJSON_IsString(lyric_url)) {
    current_lyric_url_ = base_url + lyric_url->valuestring;
    // → "http://192.168.18.89:5005/lyrics?song=L%C3%A1%20Th%C3%B9&artist="
    
    // Khởi động thread hiển thị lời bài hát
    lyric_thread_ = std::thread(&Esp32Music::LyricDisplayThread, this);
}
```

---

### **BƯỚC 4: ESP32 tạo 2 threads để xử lý**

**File:** `esp32_music.cc` → Hàm `StartStreaming()`

**Dòng 406-424:**
```cpp
bool Esp32Music::StartStreaming(const std::string& music_url) {
    // Thread 1: Tải MP3 stream từ server
    is_downloading_ = true;
    download_thread_ = std::thread(&Esp32Music::DownloadAudioStream, this, music_url);
    
    // Thread 2: Giải mã và phát nhạc
    is_playing_ = true;
    play_thread_ = std::thread(&Esp32Music::PlayAudioStream, this);
    
    return true;
}
```

---

### **BƯỚC 5: Download Thread - Tải MP3 từ server**

**File:** `esp32_music.cc` → Hàm `DownloadAudioStream()`

**HTTP Request gửi:**
```http
GET /stream_audio?id=ABC123 HTTP/1.1
Host: 192.168.18.89:5005
User-Agent: ESP32-Music-Player/1.0
Accept: */*
Range: bytes=0-
Connection: keep-alive
Cache-Control: no-cache
X-MAC-Address: AA:BB:CC:DD:EE:FF
X-Chip-ID: AABBCCDDEEFF
X-Timestamp: 1730000001
X-Dynamic-Key: A1B2C3D4E5F6...
```

**Dòng 446-515:**
```cpp
void Esp32Music::DownloadAudioStream(const std::string& music_url) {
    // 1. Mở HTTP connection
    auto http = network->CreateHttp(60000);  // 60s timeout
    http->Open("GET", music_url);
    
    // 2. Đọc data theo chunks (1KB mỗi lần)
    const size_t chunk_size = 1024;
    char buffer[chunk_size];
    
    while (is_downloading_ && is_playing_) {
        int bytes_read = http->Read(buffer, chunk_size);
        
        if (bytes_read > 0) {
            // 3. Cấp phát bộ nhớ SPIRAM cho chunk
            uint8_t* chunk_data = (uint8_t*)heap_caps_malloc(bytes_read, MALLOC_CAP_SPIRAM);
            memcpy(chunk_data, buffer, bytes_read);
            
            // 4. Đẩy vào buffer queue
            {
                std::unique_lock<std::mutex> lock(buffer_mutex_);
                
                // Chờ nếu buffer đầy (MAX_BUFFER_SIZE = 256KB)
                buffer_cv_.wait_for(lock, std::chrono::milliseconds(500), 
                    [this] { return buffer_size_ < MAX_BUFFER_SIZE; });
                
                audio_buffer_.push(AudioChunk(chunk_data, bytes_read));
                buffer_size_ += bytes_read;
                buffer_cv_.notify_one();  // Báo cho playback thread
            }
        }
    }
    
    http->Close();
}
```

**Luồng dữ liệu:**
```
Server (app.py) → HTTP Stream → ESP32 Download Thread → audio_buffer_ queue
                  ↑ 1KB/chunk                            ↑ Max 256KB buffer
```

---

### **BƯỚC 6: Server stream audio qua FFmpeg**

**File:** `app.py` → Hàm `stream_audio_endpoint()`

**Dòng 123-201:**
```python
@app.route('/stream_audio', methods=['GET'])
def stream_audio_endpoint():
    video_id = request.args.get('id')  # "ABC123"
    yt_url = f"https://www.youtube.com/watch?v={video_id}"
    
    def generate_audio_stream():
        # 1. Lấy direct audio URL từ YouTube
        with yt_dlp.YoutubeDL(ydl_opts) as ydl:
            info = ydl.extract_info(yt_url, download=False)
            audio_url = info['url']  # URL stream trực tiếp từ YouTube
        
        # 2. Chuyển đổi sang MP3 bằng FFmpeg
        ffmpeg_cmd = [
            'ffmpeg',
            '-i', audio_url,           # Input: YouTube audio stream
            '-vn',                     # Bỏ video
            '-acodec', 'libmp3lame',   # Encode MP3
            '-ab', '96k',              # Bitrate 96kbps (tối ưu cho ESP32)
            '-ar', '22050',            # Sample rate 22.05kHz
            '-ac', '1',                # Mono (1 channel)
            '-f', 'mp3',               # Format MP3
            '-'                        # Output to stdout
        ]
        
        process = subprocess.Popen(ffmpeg_cmd, stdout=subprocess.PIPE)
        
        # 3. Stream MP3 data theo chunks
        while True:
            chunk = process.stdout.read(4096)  # 4KB per chunk
            if not chunk:
                break
            yield chunk  # Gửi chunk qua HTTP response
    
    # 4. Trả về streaming response
    return Response(
        generate_audio_stream(), 
        mimetype='audio/mpeg',
        headers={
            'Content-Type': 'audio/mpeg',
            'Transfer-Encoding': 'chunked'
        }
    )
```

**Pipeline xử lý:**
```
YouTube → yt-dlp → Direct Stream URL → FFmpeg → MP3 (96kbps, 22kHz, Mono) → ESP32
                                         ↑
                                    Realtime conversion
```

---

### **BƯỚC 7: Playback Thread - Giải mã và phát nhạc**

**File:** `esp32_music.cc` → Hàm `PlayAudioStream()`

**Dòng 517-949:**
```cpp
void Esp32Music::PlayAudioStream() {
    // 1. Đợi buffer tích lũy đủ (MIN_BUFFER_SIZE = 64KB)
    {
        std::unique_lock<std::mutex> lock(buffer_mutex_);
        buffer_cv_.wait(lock, [this] { 
            return buffer_size_ >= MIN_BUFFER_SIZE || !is_downloading_; 
        });
    }
    
    // 2. Cấp phát buffer cho MP3 decoder
    uint8_t* mp3_input_buffer = (uint8_t*)heap_caps_malloc(8192, MALLOC_CAP_SPIRAM);
    int bytes_left = 0;
    uint8_t* read_ptr = nullptr;
    
    while (is_playing_) {
        // 3. Lấy chunks từ audio_buffer_
        if (bytes_left < 4096) {
            AudioChunk chunk;
            {
                std::unique_lock<std::mutex> lock(buffer_mutex_);
                chunk = audio_buffer_.front();
                audio_buffer_.pop();
                buffer_size_ -= chunk.size;
                buffer_cv_.notify_one();  // Báo download thread tiếp tục
            }
            
            // Copy vào MP3 input buffer
            memcpy(mp3_input_buffer + bytes_left, chunk.data, chunk.size);
            bytes_left += chunk.size;
            read_ptr = mp3_input_buffer;
            
            heap_caps_free(chunk.data);
        }
        
        // 4. Tìm sync word của MP3 frame
        int sync_offset = MP3FindSyncWord(read_ptr, bytes_left);
        if (sync_offset >= 0) {
            read_ptr += sync_offset;
            bytes_left -= sync_offset;
        }
        
        // 5. Giải mã MP3 frame
        int16_t pcm_buffer[2304];  // Buffer cho PCM data
        int decode_result = MP3Decode(mp3_decoder_, &read_ptr, &bytes_left, 
                                      pcm_buffer, 0);
        
        if (decode_result == 0) {
            // 6. Lấy thông tin frame
            MP3GetLastFrameInfo(mp3_decoder_, &mp3_frame_info_);
            // → sample_rate = 22050Hz, channels = 1 (mono), outputSamps = 1152
            
            // 7. Chuyển Stereo → Mono (nếu cần)
            if (mp3_frame_info_.nChans == 2) {
                std::vector<int16_t> mono_buffer;
                for (int i = 0; i < mp3_frame_info_.outputSamps; i += 2) {
                    int32_t mixed = (pcm_buffer[i] + pcm_buffer[i+1]) / 2;
                    mono_buffer.push_back(static_cast<int16_t>(mixed));
                }
                final_pcm_data = mono_buffer.data();
                final_sample_count = mono_buffer.size();
            }
            
            // 8. Gửi PCM data tới Application để phát
            AudioStreamPacket packet;
            packet.sample_rate = mp3_frame_info_.samprate;  // 22050
            packet.payload.resize(final_sample_count * sizeof(int16_t));
            memcpy(packet.payload.data(), final_pcm_data, packet.payload.size());
            
            // 9. Gửi qua Application::AddAudioData()
            Application::GetInstance().AddAudioData(std::move(packet));
            
            // 10. Cập nhật thời gian phát và hiển thị lời bài hát
            int frame_duration_ms = (mp3_frame_info_.outputSamps * 1000) / 
                                   mp3_frame_info_.samprate;
            current_play_time_ms_ += frame_duration_ms;
            UpdateLyricDisplay(current_play_time_ms_);
        }
    }
}
```

**Pipeline giải mã:**
```
audio_buffer_ → MP3 Decoder → PCM Data → Application → Audio Codec → Speaker
    ↑                ↑             ↑           ↑              ↑
 Queue 256KB    Helix-MP3    Int16 samples  Resampling    I2S Output
                (CPU decode)  22050Hz Mono   if needed     (Hardware)
```

---

### **BƯỚC 8: Application xử lý và phát âm thanh**

**File:** `application.cc` → Hàm `AddAudioData()`

**Dòng 825-867:**
```cpp
void Application::AddAudioData(AudioStreamPacket && packet) {
    auto codec = Board::GetInstance().GetAudioCodec();
    
    // Chỉ phát khi ở trạng thái IDLE (không nói chuyện)
    if (device_state_ == kDeviceStateIdle && codec->output_enabled()) {
        
        // 1. Chuyển đổi payload thành PCM data
        size_t num_samples = packet.payload.size() / sizeof(int16_t);
        std::vector<int16_t> pcm_data(num_samples);
        memcpy(pcm_data.data(), packet.payload.data(), packet.payload.size());
        
        // 2. Resample nếu sample rate không khớp
        if (packet.sample_rate != codec->output_sample_rate()) {
            // Ví dụ: packet = 22050Hz, codec = 16000Hz
            // → Cần downsample hoặc upsample
            
            if (packet.sample_rate > codec->output_sample_rate()) {
                // Chuyển codec sang sample rate cao hơn
                codec->SetOutputSampleRate(packet.sample_rate);
            } else {
                // Upsample bằng linear interpolation
                float upsample_ratio = codec->output_sample_rate() / 
                                       static_cast<float>(packet.sample_rate);
                std::vector<int16_t> resampled;
                
                for (size_t i = 0; i < pcm_data.size(); ++i) {
                    resampled.push_back(pcm_data[i]);
                    
                    // Nội suy tuyến tính
                    int interpolation_count = static_cast<int>(upsample_ratio) - 1;
                    if (interpolation_count > 0 && i + 1 < pcm_data.size()) {
                        int16_t current = pcm_data[i];
                        int16_t next = pcm_data[i + 1];
                        int32_t step = (next - current) / (interpolation_count + 1);
                        
                        for (int j = 1; j <= interpolation_count; ++j) {
                            resampled.push_back(current + step * j);
                        }
                    }
                }
                
                pcm_data = std::move(resampled);
            }
        }
        
        // 3. Đảm bảo output được bật
        if (!codec->output_enabled()) {
            codec->EnableOutput(true);
        }
        
        // 4. Gửi PCM data tới codec (I2S hardware)
        codec->OutputData(pcm_data);
        
        // 5. Cập nhật timestamp cho audio service
        audio_service_.UpdateOutputTimestamp();
    }
}
```

**Audio pipeline cuối cùng:**
```
PCM Data → Resampling → Audio Codec → I2S → DAC → Amplifier → Speaker
(16-bit)   (if needed)   (ES8311)    (DMA)  (Analog) (Hardware)  (Output)
```

---

## Sơ đồ timeline đầy đủ

```
T=0ms    : Người dùng nói "Phát bài Lá Thù"
T=100ms  : ESP32 gửi GET /stream_pcm?song=L%C3%A1%20Th%C3%B9
T=500ms  : Server tìm YouTube → Trả về {audio_url, lyric_url}
T=600ms  : ESP32 parse JSON → StartStreaming()
T=700ms  : Download thread gửi GET /stream_audio?id=ABC123
T=1000ms : Server bắt đầu FFmpeg conversion
T=1500ms : ESP32 nhận chunk đầu tiên (1KB)
T=2000ms : Buffer tích lũy đến 64KB → Playback thread bắt đầu
T=2100ms : MP3 Decoder giải mã frame đầu tiên
T=2150ms : Audio Codec phát âm thanh đầu tiên 🔊
T=2200ms : Hiển thị tên bài hát trên màn hình
T=2500ms : Lyric thread bắt đầu hiển thị lời bài hát

→ Người dùng nghe thấy nhạc sau ~2 giây
→ Download và playback chạy song song (streaming)
```

---

## Các điểm quan trọng

### 1. **Authentication ESP32 → Server**
```cpp
// esp32_music.cc
static void add_auth_headers(Http* http) {
    int64_t timestamp = esp_timer_get_time() / 1000000;
    std::string dynamic_key = generate_dynamic_key(timestamp);
    
    http->SetHeader("X-MAC-Address", get_device_mac());
    http->SetHeader("X-Chip-ID", get_device_chip_id());
    http->SetHeader("X-Timestamp", std::to_string(timestamp));
    http->SetHeader("X-Dynamic-Key", dynamic_key);  // SHA256(MAC:ChipID:Timestamp:Secret)
}
```

### 2. **Buffer Management**
```cpp
// Download thread                  // Playback thread
audio_buffer_.push(chunk) --------> audio_buffer_.pop()
buffer_size_ += size    <----------- buffer_size_ -= size
buffer_cv_.notify_one() <---------> buffer_cv_.wait()

MAX_BUFFER_SIZE = 256KB  // Giới hạn để tránh OOM
MIN_BUFFER_SIZE = 64KB   // Tối thiểu để bắt đầu phát
```

### 3. **Vietnamese Language Detection**
```cpp
// ESP32 side
bool ContainsVietnamese(const std::string& text) {
    const std::vector<std::string> vietnamese_chars = {
        "á", "à", "ả", "đ", "ê", "ô", "ơ", "ư", ...
    };
    // Check UTF-8 characters
}

// Server side (Python)
def detect_language(text):
    vietnamese_chars = ["á", "à", "đ", ...]
    for vn_char in vietnamese_chars:
        if vn_char in text:
            return "vietnamese"
```

### 4. **Error Handling**
- **Network errors:** Retry với exponential backoff (10s → 20s → 40s)
- **Decoder errors:** Skip frame và tiếp tục
- **Buffer overflow:** Wait hoặc drop chunks
- **Memory errors:** Dùng SPIRAM thay vì SRAM

### 5. **Thread Safety**
```cpp
std::mutex buffer_mutex_;           // Bảo vệ audio_buffer_
std::condition_variable buffer_cv_; // Đồng bộ download ↔ playback
std::mutex lyrics_mutex_;           // Bảo vệ lyrics data
```

---

## Tối ưu hóa hiệu suất

### ESP32 Side:
1. **SPIRAM:** Tất cả audio buffers dùng SPIRAM (>4MB)
2. **Chunk size:** 1KB (download) / 8KB (decode) để cân bằng latency/throughput
3. **Thread priority:** Download=5, Playback=3 (cao hơn idle tasks)
4. **Decoder:** Helix-MP3 (ARM-optimized, chạy trên CPU)

### Server Side:
1. **FFmpeg tối ưu:**
   - Bitrate: 96kbps (thay vì 128kbps)
   - Sample rate: 22050Hz (thay vì 44100Hz)
   - Mono: 1 channel (thay vì stereo)
   → Giảm 60% bandwidth

2. **yt-dlp cache:** Giữ URL YouTube trong 5 phút

3. **Chunked transfer:** HTTP streaming thay vì download toàn bộ

---

## Troubleshooting common issues

### Issue 1: "Buffer wait timeout"
```cpp
// esp32_music.cc line 489
buffer_cv_.wait_for(lock, std::chrono::milliseconds(500))
```
**Nguyên nhân:** Download chậm hơn playback
**Giải pháp:** Tăng MIN_BUFFER_SIZE hoặc giảm bitrate

### Issue 2: "HTTP failed: 504"
**Nguyên nhân:** Server FFmpeg timeout
**Giải pháp:** Tăng timeout trong `CreateHttp(120000)`

### Issue 3: "MP3 decode error: -2"
**Nguyên nhân:** Invalid MP3 data hoặc ID3 tag chưa skip
**Giải pháp:** Check `SkipId3Tag()` function

### Issue 4: Âm thanh bị méo
**Nguyên nhân:** Sample rate mismatch
**Giải pháp:** Check resampling logic trong `AddAudioData()`

---

## Log analysis example

```
[Esp32Music] Getting music: Lá Thù
[Esp32Music] Detected language: vietnamese
[Esp32Music] Built URL: http://192.168.18.89:5005/stream_pcm?song=L%C3%A1%20Th%C3%B9&prefer_language=vietnamese
[Server] Found video: Lá Thù - Official MV - ID: ABC123
[Esp32Music] Audio streaming started - Status: 200
[Esp32Music] Downloaded: 128K bytes, buffer: 128K, free heap: 120000
[Esp32Music] Starting playback with buffer size: 65536
[Esp32Music] 《Lá Thù》播放中...
[Application] Upsampled 1152 -> 736 samples (ratio: 0.64)
[AudioCodec] Output enabled: rate=16000Hz, channels=1
```

---

## Kết luận

**Luồng giao tiếp hoàn chỉnh:**
```
Voice Command → Download() → HTTP(/stream_pcm) → Server(yt-dlp+FFmpeg) 
     ↓
StartStreaming() → 2 Threads:
     ↓                   ↓
DownloadThread     PlaybackThread
     ↓                   ↓
HTTP(/stream_audio) → MP3Decoder → Application → AudioCodec → Speaker
```

**Latency breakdown:**
- Network RTT: ~500ms
- FFmpeg startup: ~500ms
- Buffer fill: ~1000ms
- Decode + output: ~100ms
- **Total: ~2-3 giây** từ lúc nói đến lúc nghe nhạc

**Memory usage:**
- SPIRAM: ~300KB (audio buffers)
- SRAM: ~50KB (decoder state + stacks)
- Total: ~350KB per stream

**Bandwidth:**
- Download: ~12 KB/s (96kbps MP3)
- Upload: <1 KB/s (auth headers)
