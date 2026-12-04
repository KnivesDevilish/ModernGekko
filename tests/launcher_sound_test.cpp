// The launcher's short sounds (tools/launcher_sound.hpp): a WAV read with its
// rate, channels and samples, files that aren't 16-bit PCM refused, the sound
// made into another rate and channel count, and mixing that clips instead of
// wrapping around.
#include "launcher_sound.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace moderngekko::frontend;

namespace
{
void Put16(std::vector<unsigned char>& bytes, unsigned value)
{
  bytes.push_back(static_cast<unsigned char>(value & 0xFF));
  bytes.push_back(static_cast<unsigned char>(value >> 8 & 0xFF));
}

void Put32(std::vector<unsigned char>& bytes, unsigned value)
{
  Put16(bytes, value & 0xFFFF);
  Put16(bytes, value >> 16);
}

void PutTag(std::vector<unsigned char>& bytes, const char* tag)
{
  bytes.insert(bytes.end(), tag, tag + 4);
}

// A WAV with an extra chunk before the data, as some programs write them.
std::vector<unsigned char> Wav(unsigned format, unsigned channels, unsigned rate, unsigned bits,
                               const std::vector<short>& samples)
{
  std::vector<unsigned char> bytes;
  PutTag(bytes, "RIFF");
  Put32(bytes, 0);
  PutTag(bytes, "WAVE");
  PutTag(bytes, "fmt ");
  Put32(bytes, 16);
  Put16(bytes, format);
  Put16(bytes, channels);
  Put32(bytes, rate);
  Put32(bytes, rate * channels * bits / 8);
  Put16(bytes, channels * bits / 8);
  Put16(bytes, bits);
  PutTag(bytes, "LIST");
  Put32(bytes, 3);  // odd: a padding byte follows
  bytes.insert(bytes.end(), {'a', 'b', 'c', 0});
  PutTag(bytes, "data");
  Put32(bytes, static_cast<unsigned>(samples.size() * 2));
  for (const short sample : samples)
    Put16(bytes, static_cast<unsigned short>(sample));
  return bytes;
}
}  // namespace

int main()
{
  const auto stereo = ParseWav(Wav(1, 2, 48000, 16, {100, -100, 200, -200, 300, -300}));
  if (!stereo || stereo->rate != 48000 || stereo->channels != 2 || stereo->samples.size() != 6 ||
      stereo->samples[1] != -100 || stereo->samples[5] != -300)
    return 1;
  // Refused: 8-bit, compressed, five channels, no data, not a WAV at all.
  if (ParseWav(Wav(1, 2, 48000, 8, {1, 2})) || ParseWav(Wav(2, 2, 48000, 16, {1, 2})) ||
      ParseWav(Wav(1, 5, 48000, 16, {1, 2, 3, 4, 5})) || ParseWav(Wav(1, 1, 48000, 16, {})) ||
      ParseWav({'R', 'I', 'F', 'F'}) || ParseWav({}))
    return 2;
  std::vector<unsigned char> cut = Wav(1, 1, 44100, 16, {1, 2, 3, 4});
  cut.resize(cut.size() - 3);  // the data chunk says more than the file has
  if (ParseWav(cut))
    return 3;

  // Half the rate: half the frames; mono from stereo averages both sides.
  SoundEffect ramp;
  ramp.rate = 48000;
  ramp.channels = 2;
  for (int i = 0; i < 8; ++i)
  {
    ramp.samples.push_back(static_cast<std::int16_t>(i * 100));
    ramp.samples.push_back(static_cast<std::int16_t>(i * 100 + 50));
  }
  const auto half = ConvertSound(ramp, 24000, 2);
  if (half.size() != 8 || half[0] != 0 || half[1] != 50 || half[2] != 200 || half[3] != 250)
    return 4;
  const auto mono = ConvertSound(ramp, 48000, 1);
  if (mono.size() != 8 || mono[0] != 25 || mono[1] != 125)
    return 5;
  // A faster rate: in between the samples, on the straight line.
  const auto twice = ConvertSound(ramp, 96000, 2);
  if (twice.size() != 32 || twice[2] != 50 || twice[4] != 100)
    return 6;
  if (!ConvertSound(ramp, 0, 2).empty() || !ConvertSound(ramp, 48000, 3).empty())
    return 7;

  // Mixing: added at the gain, clipped at the ends of the range.
  std::vector<std::int16_t> block = {1000, 32000, -32000, 5};
  const std::vector<std::int16_t> sound = {1000, 1000, -1000};
  if (MixInto(block.data(), block.size(), sound.data(), sound.size(), 0.5f) != 3 ||
      block[0] != 1500 || block[1] != 32500 || block[2] != -32500 || block[3] != 5)
    return 8;
  if (MixInto(block.data(), block.size(), sound.data(), sound.size(), 2.0f) != 3 ||
      block[1] != 32767 || block[2] != -32768)
    return 9;

  // A loop goes back to its start; its gain goes from one value to the
  // other across the block (fading out to 0).
  {
    std::vector<std::int16_t> loop_block(7, 0);
    const std::vector<std::int16_t> loop = {100, 200, 300};
    std::size_t at = 1;
    MixLoopInto(loop_block.data(), loop_block.size(), loop.data(), loop.size(), &at, 1.0f, 1.0f);
    if (loop_block != std::vector<std::int16_t>{200, 300, 100, 200, 300, 100, 200} || at != 2)
      return 10;
    std::vector<std::int16_t> fading(4, 0);
    at = 0;
    MixLoopInto(fading.data(), fading.size(), loop.data(), loop.size(), &at, 1.0f, 0.0f);
    if (fading != std::vector<std::int16_t>{100, 150, 150, 25} || at != 1)
      return 11;
    // Past its end (a shorter sound in its place): from its start.
    at = 9;
    std::vector<std::int16_t> one(1, 0);
    MixLoopInto(one.data(), 1, loop.data(), loop.size(), &at, 1.0f, 1.0f);
    if (one[0] != 100 || at != 1)
      return 12;
  }
  {
    SoundEffect second;
    second.rate = 1000;
    second.channels = 2;
    second.samples.assign(3000, 0);
    if (SoundSeconds(second) != 1.5 || SoundSeconds(SoundEffect{}) != 0.0)
      return 13;
  }
  // The lobby's countdown beeps: 48 kHz stereo, as long as asked, the same
  // on both sides, silent at both ends (no click) and loudest near the start.
  {
    const SoundEffect beep = Beep(880.0, 0.25);
    if (beep.rate != 48000 || beep.channels != 2 || SoundSeconds(beep) < 0.249 ||
        SoundSeconds(beep) > 0.251)
      return 14;
    int loudest_at = 0;
    int loudest = 0;
    for (std::size_t i = 0; i + 1 < beep.samples.size(); i += 2)
    {
      if (beep.samples[i] != beep.samples[i + 1])
        return 15;
      if (std::abs(beep.samples[i]) > loudest)
      {
        loudest = std::abs(beep.samples[i]);
        loudest_at = static_cast<int>(i / 2);
      }
    }
    if (beep.samples.front() != 0 || std::abs(beep.samples[beep.samples.size() - 2]) > 200 ||
        loudest < 10000 || loudest > 32767 * 0.46 || loudest_at > 48000 * 0.25 * 0.5)
      return 16;
    const SoundEffect go = Beep(1318.5, 0.6, true);
    if (SoundSeconds(go) < 0.599 || Beep(0.0, 1.0).samples.size() != 0)
      return 17;
  }

  std::puts("launcher sound: ok");
  return 0;
}
