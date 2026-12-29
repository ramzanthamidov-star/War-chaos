#include "../shared/gamedata.h"


float MusicMidiToFreq(int midi)
{
    return 440.0f*powf(2.0f, static_cast<float>(midi - 69)/12.0f);
}



float MusicNoise(unsigned long long index)
{
    unsigned long long x = index + 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30))*0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27))*0x94D049BB133111EBULL;
    x ^= x >> 31;
    return static_cast<float>((x >> 11) & 0xFFFF)/32768.0f - 1.0f;
}



Sound CreateGunSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate/6;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);

    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        // Three layers: the muzzle crack (fast bright noise), the powder thump
        // (mid sine dropping in pitch), and the pressure tail.
        float crack = RandomFloat(-1.0f, 1.0f)*expf(-90.0f*t);
        float thump = sinf(2.0f*PI*(110.0f - 300.0f*t)*t)*expf(-26.0f*t)*0.7f;
        float tail = (RandomFloat(-1.0f, 1.0f)*0.5f + sinf(2.0f*PI*55.0f*t)*0.5f)*expf(-12.0f*t)*0.35f;
        samples[i] = static_cast<short>((crack + thump + tail)*23000.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

// Tank main gun: a proper cannon. Violent crack, deep boom body, long rolling
// echo tail — nothing like the aircraft machine guns.
Sound CreateCannonSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate/2;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);

    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float crack = RandomFloat(-1.0f, 1.0f)*expf(-140.0f*t)*1.2f;
        float boom = sinf(2.0f*PI*(68.0f - 90.0f*t)*t)*expf(-9.0f*t)*0.9f;
        float sub = sinf(2.0f*PI*34.0f*t)*expf(-6.0f*t)*0.55f;
        float echo = RandomFloat(-1.0f, 1.0f)*expf(-5.5f*t)*0.22f;
        samples[i] = static_cast<short>((crack + boom + sub + echo)*20000.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

// Coaxial machine gun: a short sharp mechanical tap.
Sound CreateMachineGunSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate/16;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);

    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float snap = RandomFloat(-1.0f, 1.0f)*expf(-160.0f*t);
        float body = sinf(2.0f*PI*(190.0f - 500.0f*t)*t)*expf(-55.0f*t)*0.5f;
        samples[i] = static_cast<short>((snap + body)*20000.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}



// Radar lock-on warning: urgent alternating two-tone warble, exactly the
// shape of a NATO RWR tone. Looping it is the caller's job.
Sound CreateLockWarningSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate/2;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);
    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float freq = (fmodf(t, 0.25f) < 0.125f) ? 1040.0f : 780.0f;
        float tone = (sinf(2.0f*PI*freq*t) > 0.0f ? 1.0f : -1.0f)*0.42f;
        samples[i] = static_cast<short>(tone*14000.0f);
    }
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

// Missile inbound warning: fast high triple-chirp, far more frantic than the
// lock tone — the difference between "someone is looking at you" and "death
// is already in the air".
Sound CreateMissileWarningSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate/2;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);
    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float chirp = fmodf(t, 0.16f);
        float freq = 1350.0f + chirp*900.0f;
        float gate = chirp < 0.1f ? 1.0f : 0.0f;
        float tone = sinf(2.0f*PI*freq*t)*gate*0.5f;
        samples[i] = static_cast<short>(tone*15000.0f);
    }
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

Sound CreateExplosionSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate*3/2;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);

    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float blast = RandomFloat(-1.0f, 1.0f)*expf(-22.0f*t)*0.9f;
        float rumble = sinf(2.0f*PI*(42.0f - 12.0f*t)*t)*expf(-3.2f*t)*0.8f;
        float sub = sinf(2.0f*PI*26.0f*t)*expf(-2.6f*t)*0.5f;
        // Debris crackle: noise gated by slow pseudo-random pulses late in the tail.
        float gate = MusicNoise(static_cast<unsigned long long>(t*31.0f)) > 0.3f ? 1.0f : 0.15f;
        float crackle = RandomFloat(-1.0f, 1.0f)*expf(-2.2f*t)*0.16f*gate;
        samples[i] = static_cast<short>((blast + rumble + sub + crackle)*22000.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}



Sound CreateEngineSound()
{
    constexpr unsigned int sampleRate = 22050;
    constexpr unsigned int frames = sampleRate;
    Wave wave = {frames, sampleRate, 16, 1, malloc(frames*sizeof(short))};
    short* samples = static_cast<short*>(wave.data);

    for (unsigned int i = 0; i < frames; ++i)
    {
        float t = static_cast<float>(i)/sampleRate;
        float chug = 0.75f + 0.25f*sinf(2.0f*PI*11.0f*t);
        float value = (sinf(2.0f*PI*64.0f*t)*0.42f + sinf(2.0f*PI*128.0f*t)*0.24f + sinf(2.0f*PI*192.0f*t)*0.13f + sinf(2.0f*PI*96.0f*t)*0.18f)*chug;
        samples[i] = static_cast<short>(value*11000.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}


