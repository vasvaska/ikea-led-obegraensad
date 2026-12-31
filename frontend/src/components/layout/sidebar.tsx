import type { JSX } from "@solidjs/web";
import { type Component, createMemo, createSignal, For, Show } from "solid-js";

import { useStore } from "../../contexts/store";
import { ToggleScheduleButton } from "../../scheduler";
import type { BrightnessSchedule } from "../../types";

interface SidebarSectionProps {
  title: string;
  aside?: JSX.Element;
  children: JSX.Element;
}

export const SidebarSection: Component<SidebarSectionProps> = (props) => (
  <section class="space-y-3">
    <div class="flex items-center justify-between">
      <h3 class="section-title">{props.title}</h3>
      <Show when={props.aside}>
        <span class="text-xs font-medium tabular-nums text-fg/80">{props.aside}</span>
      </Show>
    </div>
    {props.children}
  </section>
);

interface SidebarProps {
  onRotate: (turnRight: boolean) => void;
  onPluginChange: (pluginId: number) => void;
  onBrightnessChange: (value: number, shouldSend?: boolean) => void;
  onBrightnessScheduleChange: (schedule: BrightnessSchedule, shouldSend?: boolean) => void;
  onArtnetChange: (value: number, shouldSend?: boolean) => void;
  onPersistPlugin: () => void;
  onGOLDelayChange: (value: number, shouldSend?: boolean) => void;
  onAudioWaveAutoAdjustChange: (enabled: boolean) => void;
  onAudioWaveStyleChange: (style: number) => void;
  onAudioWaveGainChange: (value: number, shouldSend?: boolean) => void;
  onAudioWaveNoiseFloorChange: (value: number, shouldSend?: boolean) => void;
  onAudioWaveContrastChange: (value: number, shouldSend?: boolean) => void;
  onAudioWaveGradientChange: (value: number, shouldSend?: boolean) => void;
}

// Indexes match AudioWaveStyle in the firmware
const AUDIO_WAVE_STYLES = ["Wave", "Ripples", "Centre out", "Spectrum"];
const AUDIO_WAVE_SPECTRUM = 3;

const toPercent = (value: number) => `${Math.round((value / 255) * 100)}%`;

export const Sidebar: Component<SidebarProps> = (props) => {
  const [store] = useStore();
  // matched by name: this build registers its own plugin set, so upstream's
  // fixed ids point at other plugins
  const activePluginName = createMemo(() =>
    (store.plugins.find((p) => p.id === store.plugin)?.name ?? "")
      .toLowerCase()
      .replace(/\s+/g, ""),
  );
  const isPlugin = (name: string) => activePluginName().includes(name);
  const [scheduleError, setScheduleError] = createSignal<string>();
  const updateBrightnessSchedule = (changes: Partial<BrightnessSchedule>, shouldSend = true) => {
    const next = { ...store.brightnessSchedule, ...changes };
    if (!next.startTime || !next.endTime) {
      setScheduleError("Start and end times are required.");
      return;
    }
    if (next.startTime === next.endTime) {
      setScheduleError("Start and end times must differ.");
      return;
    }
    setScheduleError();
    props.onBrightnessScheduleChange(next, shouldSend);
  };

  return (
    <div class="space-y-7">
      <Show
        when={!store?.isActiveScheduler}
        fallback={
          <Show when={store.schedule.length > 0}>
            <SidebarSection title="Scheduler">
              <p class="text-sm text-muted">The scheduler is cycling through plugins.</p>
              <ToggleScheduleButton />
            </SidebarSection>
          </Show>
        }
      >
        <SidebarSection title="Display Mode">
          <select
            class="input"
            onChange={(e) => props.onPluginChange(parseInt(e.currentTarget.value, 10))}
            value={store?.plugin}
          >
            <For each={store?.plugins}>
              {(plugin) => <option value={plugin.id}>{plugin.name}</option>}
            </For>
          </select>
          <button type="button" onClick={props.onPersistPlugin} class="btn w-full">
            <i class="fa-regular fa-star" />
            Set as default
          </button>
        </SidebarSection>
      </Show>

      <SidebarSection title="Rotation" aside={`${[0, 90, 180, 270][store?.rotation || 0]}°`}>
        <div class="grid grid-cols-2 gap-2">
          <button type="button" onClick={() => props.onRotate(false)} class="btn">
            <i class="fa-solid fa-rotate-left" />
            Left
          </button>
          <button type="button" onClick={() => props.onRotate(true)} class="btn">
            <i class="fa-solid fa-rotate-right" />
            Right
          </button>
        </div>
      </SidebarSection>

      <SidebarSection title="Max Brightness" aside={toPercent(store?.baseBrightness ?? 255)}>
        <div class="flex items-center gap-3 text-muted">
          <i class="fa-regular fa-sun text-xs" />
          <input
            type="range"
            min="0"
            max="255"
            aria-label="Base brightness"
            value={store?.baseBrightness}
            onInput={(e) => props.onBrightnessChange(parseInt(e.currentTarget.value, 10))}
            onPointerUp={(e) => props.onBrightnessChange(parseInt(e.currentTarget.value, 10), true)}
            onKeyUp={(e) => props.onBrightnessChange(parseInt(e.currentTarget.value, 10), true)}
          />
          <i class="fa-solid fa-sun" />
        </div>
      </SidebarSection>

      <SidebarSection
        title="Night Mode"
        aside={
          store.brightnessSchedule.enabled
            ? store.brightnessSchedule.active
              ? "Active"
              : "Waiting"
            : undefined
        }
      >
        <label class="flex cursor-pointer items-center justify-between gap-3 text-sm">
          <span>Scheduled brightness</span>
          <input
            type="checkbox"
            class="switch"
            checked={store.brightnessSchedule.enabled}
            onChange={(e) => updateBrightnessSchedule({ enabled: e.currentTarget.checked })}
          />
        </label>

        <Show when={store.brightnessSchedule.enabled}>
          <div class="space-y-3 rounded-xl border border-line bg-canvas/40 p-3">
            <div class="grid grid-cols-2 gap-2">
              <label class="space-y-1 text-xs text-muted">
                <span>From</span>
                <input
                  type="time"
                  value={store.brightnessSchedule.startTime}
                  class="input py-2"
                  onChange={(e) => updateBrightnessSchedule({ startTime: e.currentTarget.value })}
                />
              </label>
              <label class="space-y-1 text-xs text-muted">
                <span>To</span>
                <input
                  type="time"
                  value={store.brightnessSchedule.endTime}
                  class="input py-2"
                  onChange={(e) => updateBrightnessSchedule({ endTime: e.currentTarget.value })}
                />
              </label>
            </div>
            <div class="space-y-2">
              <div class="flex justify-between text-xs text-muted">
                <label for="scheduled-brightness">Brightness</label>
                <span class="tabular-nums text-fg/80">
                  {toPercent(store.brightnessSchedule.brightness)}
                </span>
              </div>
              <input
                id="scheduled-brightness"
                type="range"
                min="0"
                max="255"
                value={store.brightnessSchedule.brightness}
                onInput={(e) =>
                  updateBrightnessSchedule(
                    { brightness: parseInt(e.currentTarget.value, 10) },
                    false,
                  )
                }
                onPointerUp={(e) =>
                  updateBrightnessSchedule({ brightness: parseInt(e.currentTarget.value, 10) })
                }
                onKeyUp={(e) =>
                  updateBrightnessSchedule({ brightness: parseInt(e.currentTarget.value, 10) })
                }
              />
            </div>
            <Show when={scheduleError()}>
              <div class="text-xs text-danger">{scheduleError()}</div>
            </Show>
          </div>
        </Show>
      </SidebarSection>

      <Show when={isPlugin("artnet") && !store?.isActiveScheduler}>
        <SidebarSection title="ArtNet Universe" aside={store?.artnetUniverse}>
          <input
            type="range"
            min="0"
            max="255"
            aria-label="ArtNet universe"
            value={store?.artnetUniverse}
            onInput={(e) => props.onArtnetChange(parseInt(e.currentTarget.value, 10))}
            onPointerUp={(e) => props.onArtnetChange(parseInt(e.currentTarget.value, 10), true)}
          />
        </SidebarSection>
      </Show>

      <Show when={isPlugin("life") && !store?.isActiveScheduler}>
        <SidebarSection title="Time Step Delay" aside={`${store?.GOLDelay} ms`}>
          <input
            type="range"
            min="1"
            max="4000"
            aria-label="Time step delay"
            value={store?.GOLDelay}
            onInput={(e) => props.onGOLDelayChange(parseInt(e.currentTarget.value, 10))}
            onPointerUp={(e) => props.onGOLDelayChange(parseInt(e.currentTarget.value, 10), true)}
          />
        </SidebarSection>
      </Show>

      <Show when={isPlugin("audiowave") && !store?.isActiveScheduler}>
        <SidebarSection title="Audio Wave">
          <div class="space-y-2">
            <label for="audio-wave-style" class="block text-xs text-muted">
              Style
            </label>
            <select
              id="audio-wave-style"
              class="input"
              onChange={(e) => props.onAudioWaveStyleChange(parseInt(e.currentTarget.value, 10))}
              value={store.audioWaveStyle}
            >
              <For each={AUDIO_WAVE_STYLES}>
                {(name, index) => <option value={index()}>{name}</option>}
              </For>
            </select>
          </div>
          <label class="flex cursor-pointer items-center justify-between gap-3 text-sm">
            <span>Automatic adjustment</span>
            <input
              type="checkbox"
              class="switch"
              checked={store.audioWaveAutoAdjust}
              onChange={(e) => props.onAudioWaveAutoAdjustChange(e.currentTarget.checked)}
            />
          </label>
          <p class="text-xs text-muted">
            Follows music volume and background sound continuously. Allow a few seconds to settle.
          </p>
          <Show when={!store.audioWaveAutoAdjust}>
            <div class="space-y-2">
              <div class="flex justify-between text-xs text-muted">
                <label for="audio-wave-gain">Gain</label>
                <span class="tabular-nums text-fg/80">{store.audioWaveGain.toFixed(2)}×</span>
              </div>
              <input
                id="audio-wave-gain"
                type="range"
                min="1"
                max="200"
                step="1"
                value={Math.round(store.audioWaveGain * 100)}
                onInput={(e) => props.onAudioWaveGainChange(Number(e.currentTarget.value) / 100)}
                onChange={(e) =>
                  props.onAudioWaveGainChange(Number(e.currentTarget.value) / 100, true)
                }
              />
            </div>
            <div class="space-y-2">
              <div class="flex justify-between text-xs text-muted">
                <label for="audio-wave-noise-floor">Noise floor</label>
                <span class="tabular-nums text-fg/80">{store.audioWaveNoiseFloor.toFixed(3)}</span>
              </div>
              <input
                id="audio-wave-noise-floor"
                type="range"
                min="0"
                max="500"
                step="1"
                value={Math.round(store.audioWaveNoiseFloor * 1000)}
                onInput={(e) =>
                  props.onAudioWaveNoiseFloorChange(Number(e.currentTarget.value) / 1000)
                }
                onChange={(e) =>
                  props.onAudioWaveNoiseFloorChange(Number(e.currentTarget.value) / 1000, true)
                }
              />
            </div>
          </Show>
          <Show when={store.audioWaveStyle !== AUDIO_WAVE_SPECTRUM}>
            <div class="space-y-2">
              <div class="flex justify-between text-xs text-muted">
                <label for="audio-wave-contrast">Beat contrast</label>
                <span class="tabular-nums text-fg/80">{store.audioWaveContrast.toFixed(2)}</span>
              </div>
              <input
                id="audio-wave-contrast"
                type="range"
                min="1"
                max="300"
                step="1"
                value={Math.round(store.audioWaveContrast * 100)}
                onInput={(e) => props.onAudioWaveContrastChange(Number(e.currentTarget.value) / 100)}
                onChange={(e) =>
                  props.onAudioWaveContrastChange(Number(e.currentTarget.value) / 100, true)
                }
              />
              <p class="text-xs text-muted">
                Higher values darken the gaps between beats. Balanced automatically for maximum
                brightness.
              </p>
            </div>
            <div class="space-y-2">
              <div class="flex justify-between text-xs text-muted">
                <label for="audio-wave-gradient">Gradient steepness</label>
                <span class="tabular-nums text-fg/80">{store.audioWaveGradient.toFixed(2)}</span>
              </div>
              <input
                id="audio-wave-gradient"
                type="range"
                min="1"
                max="300"
                step="1"
                value={Math.round(store.audioWaveGradient * 100)}
                onInput={(e) => props.onAudioWaveGradientChange(Number(e.currentTarget.value) / 100)}
                onChange={(e) =>
                  props.onAudioWaveGradientChange(Number(e.currentTarget.value) / 100, true)
                }
              />
            </div>
          </Show>
        </SidebarSection>
      </Show>
    </div>
  );
};

export default Sidebar;
