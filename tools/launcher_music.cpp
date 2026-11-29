#include "launcher_music.hpp"
#include "text_paths.hpp"

#define DR_MP3_IMPLEMENTATION
#include "third_party/dr_mp3.h"
// stb_vorbis.c is built on its own (as C); here only its declarations.
#define STB_VORBIS_HEADER_ONLY
#include "third_party/stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY

#include <cstdio>

#if defined(MODERNGEKKO_HAS_CUBEB)
#include "AudioCommon/CubebUtils.h"

#include <cubeb/cubeb.h>
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
#include <pulse/error.h>
#include <pulse/simple.h>

#include <condition_variable>
#include <thread>
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace moderngekko::frontend
{
// The music, its volume, and the short sounds playing over it, as the audio
// output reads them.
struct MusicPlayer::Decoder
{
  // The music file, by its extension: .ogg (Ogg Vorbis, stb_vorbis), which
  // loops without a gap, or .mp3 (dr_mp3).
  stb_vorbis* vorbis = nullptr;
  drmp3 mp3{};
  bool mp3_open = false;
  std::uint32_t channels = 0;
  std::uint32_t rate = 0;
  std::atomic<float> gain{1.0f};          // the music's
  std::atomic<float> effects_gain{1.0f};  // the sounds'
  // Held: the music waits where it is, silent; the sounds are still heard.
  std::atomic<bool> held{false};
  struct Voice
  {
    std::vector<drmp3_int16> samples;  // at the music's rate and channels
    std::size_t at = 0;
  };
  std::mutex voices_mutex;
  std::vector<Voice> voices;
  // The sound that loops (PlayLoop), under voices_mutex: samples to wait
  // before it starts, and, fading out, how many of the fade are left.
  struct Loop
  {
    std::vector<drmp3_int16> samples;
    std::size_t at = 0;
    std::size_t wait = 0;
    bool fading = false;
    std::size_t fade_left = 0;
    std::size_t fade_length = 0;
  };
  std::optional<Loop> loop;
};

#if defined(MODERNGEKKO_HAS_CUBEB)
struct MusicPlayer::Output
{
  // On Windows, cubeb's WASAPI backend must be used from a thread where COM
  // is set up; Dolphin's helper runs every cubeb call on such a thread.
  // Elsewhere it runs them on the calling thread.
  std::unique_ptr<CubebUtils::CoInitSyncWorker> worker;
  cubeb* context = nullptr;
  cubeb_stream* stream = nullptr;
};
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
// Linux, where ModernGekko builds Dolphin without cubeb: the music goes to
// the sound server (PulseAudio, or PipeWire standing in for it) from a
// thread of its own, which decodes a little and hands it over, again and
// again. The server waits when it has enough, which paces the thread.
struct MusicPlayer::Output
{
  std::string name;
  pa_sample_spec format{};
  std::thread thread;
  std::mutex mutex;
  std::condition_variable wake;
  bool paused = false;
  bool stopping = false;
  // Counts Resume() calls: after the sound server failed, the next resume
  // (when the game closes) tries again.
  std::uint64_t resumes = 0;
};
#else
struct MusicPlayer::Output
{
};
#endif

namespace
{
// Opens path into decoder (Ogg Vorbis or MP3, by the extension). False when
// it can't be opened or decoded, or isn't mono or stereo.
bool OpenMusic(MusicPlayer::Decoder& decoder, const std::filesystem::path& path)
{
  std::string extension = text::PathText(path.extension());
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (extension == ".ogg")
  {
#ifdef _WIN32
    std::FILE* file = _wfopen(path.c_str(), L"rb");
#else
    std::FILE* file = std::fopen(path.c_str(), "rb");
#endif
    if (!file)
      return false;
    int error = 0;
    // stb_vorbis closes the file when it is done with it, also on failure.
    decoder.vorbis = stb_vorbis_open_file(file, 1, &error, nullptr);
    if (!decoder.vorbis)
      return false;
    const stb_vorbis_info info = stb_vorbis_get_info(decoder.vorbis);
    decoder.channels = info.channels > 0 ? static_cast<std::uint32_t>(info.channels) : 0;
    decoder.rate = info.sample_rate;
  }
  else
  {
#ifdef _WIN32
    decoder.mp3_open = drmp3_init_file_w(&decoder.mp3, path.c_str(), nullptr);
#else
    decoder.mp3_open = drmp3_init_file(&decoder.mp3, path.c_str(), nullptr);
#endif
    if (!decoder.mp3_open)
      return false;
    decoder.channels = decoder.mp3.channels;
    decoder.rate = decoder.mp3.sampleRate;
  }
  return decoder.channels >= 1 && decoder.channels <= 2 && decoder.rate != 0;
}

void CloseMusic(MusicPlayer::Decoder& decoder)
{
  if (decoder.vorbis)
    stb_vorbis_close(decoder.vorbis);
  decoder.vorbis = nullptr;
  if (decoder.mp3_open)
    drmp3_uninit(&decoder.mp3);
  decoder.mp3_open = false;
}

// Up to `frames` frames of 16-bit samples from where the music is; 0 at
// its end.
long DecodeMusic(MusicPlayer::Decoder& decoder, drmp3_int16* samples, long frames)
{
  // Sounds only (Play with no file): no music to read.
  if (!decoder.vorbis && !decoder.mp3_open)
    return 0;
  if (decoder.vorbis)
  {
    return stb_vorbis_get_samples_short_interleaved(
        decoder.vorbis, static_cast<int>(decoder.channels), samples,
        static_cast<int>(frames * static_cast<long>(decoder.channels)));
  }
  return static_cast<long>(
      drmp3_read_pcm_frames_s16(&decoder.mp3, static_cast<drmp3_uint64>(frames), samples));
}

// Back to the music's first frame. False when the file won't seek.
bool RewindMusic(MusicPlayer::Decoder& decoder)
{
  if (!decoder.vorbis && !decoder.mp3_open)
    return false;
  if (decoder.vorbis)
    return stb_vorbis_seek_start(decoder.vorbis) != 0;
  return drmp3_seek_to_pcm_frame(&decoder.mp3, 0);
}

#if defined(MODERNGEKKO_HAS_CUBEB) || defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
// The slider's 0 to 100 as a gain: squared, so the low half of the slider is
// as useful as the top half to the ear.
float Gain(int volume)
{
  const float level = static_cast<float>(std::clamp(volume, 0, 100)) / 100.0f;
  return level * level;
}

// The sounds' level for a slider value: as the slider reads, so a sound
// stays clear at the music's usual volume.
float EffectsGain(int volume)
{
  return static_cast<float>(std::clamp(volume, 0, 100)) / 100.0f;
}

// The next frames of music at its volume, with the sounds playing over it
// added in; a sound that has ended is let go.
void MixMusic(MusicPlayer::Decoder& decoder, drmp3_int16* samples, long frames);

// The next frames of music, starting over at the end of the file so it
// loops. A file that can't be decoded any further gives silence.
void ReadMusic(MusicPlayer::Decoder& decoder, drmp3_int16* samples, long frames)
{
  const long channels = static_cast<long>(decoder.channels);
  long written = 0;
  bool restarted = false;
  while (written < frames)
  {
    const long read = DecodeMusic(decoder, samples + written * channels, frames - written);
    if (read <= 0)
    {
      // The end: back to the start once. Nothing again right after means
      // the file can't be decoded; the rest is silence.
      if (restarted || !RewindMusic(decoder))
      {
        std::fill(samples + written * channels, samples + frames * channels, drmp3_int16{0});
        return;
      }
      restarted = true;
      continue;
    }
    restarted = false;
    written += read;
  }
}

void MixMusic(MusicPlayer::Decoder& decoder, drmp3_int16* samples, long frames)
{
  const std::size_t count = static_cast<std::size_t>(frames) * decoder.channels;
  if (decoder.held.load())
    std::fill(samples, samples + count, drmp3_int16{0});
  else
    ReadMusic(decoder, samples, frames);
  const float gain = decoder.gain.load();
  if (gain < 1.0f)
  {
    for (std::size_t i = 0; i < count; ++i)
      samples[i] = static_cast<drmp3_int16>(static_cast<float>(samples[i]) * gain);
  }
  const float effects_gain = decoder.effects_gain.load();
  std::lock_guard lock(decoder.voices_mutex);
  for (MusicPlayer::Decoder::Voice& voice : decoder.voices)
  {
    voice.at += MixInto(samples, count, voice.samples.data() + voice.at,
                        voice.samples.size() - voice.at, effects_gain);
  }
  std::erase_if(decoder.voices, [](const MusicPlayer::Decoder::Voice& voice) {
    return voice.at >= voice.samples.size();
  });
  if (decoder.loop)
  {
    MusicPlayer::Decoder::Loop& loop = *decoder.loop;
    const std::size_t waited = std::min(loop.wait, count);
    loop.wait -= waited;
    std::size_t length = count - waited;
    float gain_from = effects_gain;
    float gain_to = effects_gain;
    if (loop.fading)
    {
      length = std::min(length, loop.fade_left);
      const float total = static_cast<float>(loop.fade_length);
      gain_from = effects_gain * static_cast<float>(loop.fade_left) / total;
      loop.fade_left -= length;
      gain_to = effects_gain * static_cast<float>(loop.fade_left) / total;
    }
    MixLoopInto(samples + waited, length, loop.samples.data(), loop.samples.size(), &loop.at,
                gain_from, gain_to);
    if (loop.fading && loop.fade_left == 0)
      decoder.loop.reset();
  }
}
#endif

#if defined(MODERNGEKKO_HAS_CUBEB)
// The audio device asks for more sound. Runs on cubeb's audio thread.
long FeedMusic(cubeb_stream*, void* user, const void*, void* output, long frames)
{
  MixMusic(*static_cast<MusicPlayer::Decoder*>(user), static_cast<drmp3_int16*>(output),
           frames);
  return frames;
}

void MusicStateChanged(cubeb_stream*, void*, cubeb_state state)
{
  if (state == CUBEB_STATE_ERROR)
    std::cerr << "music: the audio device stopped with an error\n";
}
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
// Frames decoded and handed over at a time: about a fortieth of a second.
constexpr long BLOCK_FRAMES = 1024;

pa_simple* ConnectMusic(const MusicPlayer::Output& output)
{
  // 60 ms waiting at the server: a sound or a volume change is heard that
  // soon, and it is enough to ride out a busy moment.
  pa_buffer_attr buffering;
  buffering.maxlength = static_cast<std::uint32_t>(-1);
  buffering.tlength = static_cast<std::uint32_t>(pa_usec_to_bytes(60000, &output.format));
  buffering.prebuf = static_cast<std::uint32_t>(-1);
  buffering.minreq = static_cast<std::uint32_t>(-1);
  buffering.fragsize = static_cast<std::uint32_t>(-1);
  int error = 0;
  // The name is how the system's volume mixer lists the music.
  pa_simple* connection =
      pa_simple_new(nullptr, output.name.c_str(), PA_STREAM_PLAYBACK, nullptr,
                    output.name.c_str(), &output.format, nullptr, &buffering, &error);
  if (!connection)
    std::cerr << "music: no audio device (" << pa_strerror(error) << ")\n";
  return connection;
}

// Drops what is still waiting to play, and the music's place in the mixer.
void Disconnect(pa_simple*& connection)
{
  if (!connection)
    return;
  int error = 0;
  pa_simple_flush(connection, &error);
  pa_simple_free(connection);
  connection = nullptr;
}

// The music thread. connection is open when it starts.
void PlayMusic(MusicPlayer::Output& output, MusicPlayer::Decoder& decoder, pa_simple* connection)
{
  const std::size_t channels = decoder.channels;
  std::vector<drmp3_int16> block(static_cast<std::size_t>(BLOCK_FRAMES) * channels);
  // While paused: until the player resumes or stops.
  const auto wait_while_paused = [&] {
    std::unique_lock lock(output.mutex);
    output.wake.wait(lock, [&] { return output.stopping || !output.paused; });
  };
  // After the sound server failed: until the next resume, or a stop.
  const auto wait_for_next_resume = [&] {
    std::unique_lock lock(output.mutex);
    const std::uint64_t seen = output.resumes;
    output.wake.wait(lock, [&] { return output.stopping || output.resumes != seen; });
  };
  for (;;)
  {
    bool paused = false;
    {
      std::lock_guard lock(output.mutex);
      if (output.stopping)
        break;
      paused = output.paused;
    }
    if (paused)
    {
      // While the game runs nothing of the music stays queued, and the
      // music leaves the mixer.
      Disconnect(connection);
      wait_while_paused();
      continue;
    }
    if (!connection)
    {
      connection = ConnectMusic(output);
      if (!connection)
      {
        wait_for_next_resume();
        continue;
      }
    }
    MixMusic(decoder, block.data(), BLOCK_FRAMES);
    int error = 0;
    if (pa_simple_write(connection, block.data(), block.size() * sizeof(drmp3_int16), &error) <
        0)
    {
      std::cerr << "music: the audio device stopped (" << pa_strerror(error) << ")\n";
      Disconnect(connection);
      wait_for_next_resume();
    }
  }
  Disconnect(connection);
}
#endif
}  // namespace

MusicPlayer::MusicPlayer(std::string name) : m_name(std::move(name))
{
}

MusicPlayer::~MusicPlayer()
{
  Stop();
}

bool MusicPlayer::Play(const std::filesystem::path& path, int volume, bool held)
{
  Stop();
  std::error_code ec;
  if (!path.empty() && !std::filesystem::is_regular_file(path, ec))
  {
    std::cerr << "music: no " << text::PathText(path) << '\n';
    return false;
  }
#if !defined(MODERNGEKKO_HAS_CUBEB) && !defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  (void)volume;
  (void)held;
  std::cerr << "music: this build has no audio output\n";
  return false;
#else
  m_decoder = std::make_unique<Decoder>();
  m_decoder->gain = Gain(volume);
  m_decoder->effects_gain = EffectsGain(volume);
  m_decoder->held = held;
  if (path.empty())
  {
    // Sounds only: silence at 48 kHz stereo, with the sounds mixed in.
    m_decoder->rate = 48000;
    m_decoder->channels = 2;
    m_decoder->held = true;
  }
  else if (!OpenMusic(*m_decoder, path))
  {
    std::cerr << "music: can't decode " << text::PathText(path) << '\n';
    CloseMusic(*m_decoder);
    m_decoder.reset();
    return false;
  }

  m_output = std::make_unique<Output>();
  bool started = false;
#if defined(MODERNGEKKO_HAS_CUBEB)
  m_output->worker = std::make_unique<CubebUtils::CoInitSyncWorker>("Music");
  Output& output = *m_output;
  Decoder& decoder = *m_decoder;
  const std::string name = m_name;
  m_output->worker->Execute([&] {
    if (cubeb_init(&output.context, name.c_str(), nullptr) != CUBEB_OK)
    {
      output.context = nullptr;
      return;
    }
    cubeb_stream_params params{};
    params.format = CUBEB_SAMPLE_S16NE;
    params.rate = decoder.rate;
    params.channels = decoder.channels;
    params.layout = decoder.channels == 1 ? CUBEB_LAYOUT_MONO : CUBEB_LAYOUT_STEREO;
    params.prefs = CUBEB_STREAM_PREF_NONE;
    // 60 ms of buffering: a sound is heard about that soon, and it is still
    // light on the CPU.
    std::uint32_t latency = params.rate * 6 / 100;
    std::uint32_t minimum = 0;
    if (cubeb_get_min_latency(output.context, &params, &minimum) == CUBEB_OK)
      latency = std::max(latency, minimum);
    if (cubeb_stream_init(output.context, &output.stream, name.c_str(), nullptr, nullptr,
                          nullptr, &params, latency, FeedMusic, MusicStateChanged,
                          &decoder) != CUBEB_OK)
    {
      output.stream = nullptr;
      return;
    }
    started = cubeb_stream_start(output.stream) == CUBEB_OK;
  });
  if (!started)
    std::cerr << "music: no audio device\n";
#else
  m_output->name = m_name;
  m_output->format.format = PA_SAMPLE_S16NE;
  m_output->format.rate = m_decoder->rate;
  m_output->format.channels = static_cast<std::uint8_t>(m_decoder->channels);
  // The first connection here, so Play can tell at once whether there is a
  // sound server at all.
  if (pa_simple* connection = ConnectMusic(*m_output))
  {
    m_output->thread =
        std::thread(PlayMusic, std::ref(*m_output), std::ref(*m_decoder), connection);
    started = true;
  }
#endif
  if (!started)
  {
    Stop();
    return false;
  }
  std::cerr << "music: playing " << path.filename().string() << '\n';
  return true;
#endif
}

void MusicPlayer::SetVolume(int volume)
{
#if defined(MODERNGEKKO_HAS_CUBEB) || defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_decoder)
  {
    m_decoder->gain = Gain(volume);
    m_decoder->effects_gain = EffectsGain(volume);
  }
#else
  (void)volume;
#endif
}

void MusicPlayer::SetMusicVolume(int volume)
{
#if defined(MODERNGEKKO_HAS_CUBEB) || defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_decoder)
    m_decoder->gain = Gain(volume);
#else
  (void)volume;
#endif
}

void MusicPlayer::Hold(bool held)
{
#if defined(MODERNGEKKO_HAS_CUBEB) || defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_decoder)
    m_decoder->held = held;
#else
  (void)held;
#endif
}

void MusicPlayer::PlayEffect(const SoundEffect& sound)
{
  if (!m_decoder || !m_output)
    return;
  Decoder::Voice voice;
  voice.samples = ConvertSound(sound, static_cast<int>(m_decoder->rate),
                               static_cast<int>(m_decoder->channels));
  if (voice.samples.empty())
    return;
  std::lock_guard lock(m_decoder->voices_mutex);
  m_decoder->voices.push_back(std::move(voice));
}

void MusicPlayer::PlayLoop(const SoundEffect& sound, double delay)
{
  if (!m_decoder || !m_output)
    return;
  Decoder::Loop loop;
  loop.samples = ConvertSound(sound, static_cast<int>(m_decoder->rate),
                              static_cast<int>(m_decoder->channels));
  if (loop.samples.empty())
    return;
  loop.wait = static_cast<std::size_t>(std::max(0.0, delay) * m_decoder->rate) *
              m_decoder->channels;
  std::lock_guard lock(m_decoder->voices_mutex);
  m_decoder->loop = std::move(loop);
}

void MusicPlayer::StopLoop(double fade)
{
  if (!m_decoder)
    return;
  std::lock_guard lock(m_decoder->voices_mutex);
  if (!m_decoder->loop)
    return;
  Decoder::Loop& loop = *m_decoder->loop;
  if (fade <= 0.0 || loop.wait > 0)
  {
    m_decoder->loop.reset();
    return;
  }
  if (loop.fading)
    return;
  loop.fading = true;
  loop.fade_length = std::max<std::size_t>(
      1, static_cast<std::size_t>(fade * m_decoder->rate) * m_decoder->channels);
  loop.fade_left = loop.fade_length;
}

void MusicPlayer::Pause()
{
#if defined(MODERNGEKKO_HAS_CUBEB)
  if (m_output && m_output->stream)
  {
    cubeb_stream* stream = m_output->stream;
    m_output->worker->Execute([stream] { cubeb_stream_stop(stream); });
  }
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_output)
  {
    std::lock_guard lock(m_output->mutex);
    m_output->paused = true;
    m_output->wake.notify_all();
  }
#endif
}

void MusicPlayer::Resume()
{
#if defined(MODERNGEKKO_HAS_CUBEB)
  if (m_output && m_output->stream)
  {
    cubeb_stream* stream = m_output->stream;
    m_output->worker->Execute([stream] { cubeb_stream_start(stream); });
  }
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_output)
  {
    std::lock_guard lock(m_output->mutex);
    m_output->paused = false;
    ++m_output->resumes;
    m_output->wake.notify_all();
  }
#endif
}

void MusicPlayer::Stop()
{
  // The output first: once it is gone, nothing reads the decoder any more.
#if defined(MODERNGEKKO_HAS_CUBEB)
  if (m_output)
  {
    Output& output = *m_output;
    output.worker->Execute([&output] {
      if (output.stream)
      {
        cubeb_stream_stop(output.stream);
        cubeb_stream_destroy(output.stream);
        output.stream = nullptr;
      }
      if (output.context)
      {
        cubeb_destroy(output.context);
        output.context = nullptr;
      }
    });
    m_output.reset();
  }
#elif defined(MODERNGEKKO_HAS_PULSE_SIMPLE)
  if (m_output)
  {
    {
      std::lock_guard lock(m_output->mutex);
      m_output->stopping = true;
      m_output->wake.notify_all();
    }
    if (m_output->thread.joinable())
      m_output->thread.join();
    m_output.reset();
  }
#endif
  if (m_decoder)
  {
    CloseMusic(*m_decoder);
    m_decoder.reset();
  }
}
}  // namespace moderngekko::frontend
