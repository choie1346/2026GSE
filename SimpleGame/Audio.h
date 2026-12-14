#pragma once
namespace Audio {
enum class Theme {Title,Village,Forest,Boss,Ending,Count};
enum class Effect {Click,Open,Close,Coin,Quest,Pickup,Potion,Rune,Bell,Deny,Death,Swing,Hit,Hurt,Step,Count};
struct Settings {float music,effects;bool muted,available;};
void Initialize(bool playback=true);
void Shutdown();
void Update(float seconds);
void SetTheme(Theme theme);
void Play(Effect effect);
void SetMusicVolume(float volume);
void SetEffectsVolume(float volume);
void ToggleMute();
Settings GetSettings();
void SelfTest();
}
