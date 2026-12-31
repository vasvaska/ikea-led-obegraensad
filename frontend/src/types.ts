export const SYSTEM_STATUS = {
  NONE: "draw",
  WSBINARY: "wsbinary",
  UPDATE: "update",
  LOADING: "loading",
} as const;

export type SYSTEM_STATUS = (typeof SYSTEM_STATUS)[keyof typeof SYSTEM_STATUS];

export interface ScheduleItem {
  pluginId: number;
  duration: number;
}

export type BrightnessSchedule = {
  enabled: boolean;
  startTime: string;
  endTime: string;
  brightness: number;
  active: boolean;
};

export interface StoreActions {
  setIsActiveScheduler: (isActive: boolean) => void;
  setRotation: (rotation: number) => void;
  setPlugins: (plugins: []) => void;
  setPlugin: (plugin: number) => void;
  setBaseBrightness: (brightness: number) => void;
  setBrightness: (brightness: number) => void;
  setMaxBrightness: (maxBrightness: number) => void;
  setBrightnessSchedule: (schedule: BrightnessSchedule) => void;
  setIndexMatrix: (indexMatrix: number[]) => void;
  setLeds: (leds: number[]) => void;
  setSystemStatus: (systemStatus: SYSTEM_STATUS) => void;
  setSchedule: (items: ScheduleItem[]) => void;
  setArtnetUniverse: (artnetUniverse: number) => void;
  setGOLDelay: (GOLDelay: number) => void;
  setLivePreview: (enabled: boolean) => void;
  setPower: (power: boolean) => void;
  send: (message: string | ArrayBuffer) => void;
  setAudioWaveAutoAdjust: (enabled: boolean) => void;
  setAudioWaveStyle: (style: number) => void;
  setAudioWaveGain: (audioWaveGain: number) => void;
  setAudioWaveNoiseFloor: (audioWaveNoiseFloor: number) => void;
  setAudioWaveContrast: (contrast: number) => void;
  setAudioWaveGradient: (audioWaveGradient: number) => void;
}

export interface Store {
  isActiveScheduler: boolean;
  rotation: number;
  baseBrightness: number;
  brightness: number;
  maxBrightness: number;
  brightnessSchedule: BrightnessSchedule;
  indexMatrix: number[];
  leds: number[];
  plugins: { id: number; name: string }[];
  plugin: number;
  artnetUniverse: number;
  GOLDelay: number;
  systemStatus: SYSTEM_STATUS;
  connectionState: () => number;
  connectionStatus?: string;
  schedule: ScheduleItem[];
  audioWaveAutoAdjust: boolean;
  audioWaveStyle: number;
  audioWaveGain: number;
  audioWaveNoiseFloor: number;
  audioWaveGradient: number;
  audioWaveContrast: number;
  livePreview: boolean;
  power: boolean;
}

export interface IToastContext {
  toast: (text: string, duration: number) => void;
}
