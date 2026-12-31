import { useEffect, useRef, useState } from "react";
import { AudioPreviewEngine, SAFE_START_MASTER_DB, type AuditionSource, type MaskerMode } from "../audio/previewEngine";
import { appliedCeiling, MAX_MPO_DB_SPL } from "../dsp/mpo";
import type { Profile } from "../dsp/profile";
import { MICRO_SUBTITLES } from "../content/explainerCopy";
import { Panel, Slider, Toggle } from "./common";

const SOURCE_LABELS: Record<AuditionSource, string> = {
  speech: "Speech",
  cafe: "Café",
  music: "Music",
  file: "Local file",
};

const MASKER_LABELS: Record<MaskerMode, string> = {
  0: "Off",
  1: "Pink",
  2: "Brown",
};

export function AudioPreviewPanel({
  profile,
  onUpdateBlend,
  onUpdateMasker,
  notify,
}: {
  profile: Profile;
  onUpdateBlend: (blendPct: number) => void;
  onUpdateMasker: (mode: MaskerMode, level: number) => void;
  notify: (m: string) => void;
}) {
  const engineRef = useRef<AudioPreviewEngine | null>(null);
  const audioFileRef = useRef<HTMLInputElement>(null);

  const [playing, setPlaying] = useState(false);
  const [source, setSource] = useState<AuditionSource>("speech");
  const [bypass, setBypass] = useState(false); // false = Solisona NAL-NL2 Fitted
  const [simulateLoss, setSimulateLoss] = useState(false);
  const [masterDb, setMasterDb] = useState(SAFE_START_MASTER_DB);
  const [userFileName, setUserFileName] = useState<string | null>(null);
  const [levels, setLevels] = useState({ input: -60, output: -60 });

  const blendPct = profile.stream_blend?.blend_pct ?? 0;
  const maskerMode = (profile.comfort?.masker_mode ?? 0) as MaskerMode;
  const maskerLevel = profile.comfort?.masker_level ?? 20;

  const effL = appliedCeiling(profile.mpo.left.user_ceiling_db_spl, profile.fitting.left.bands.map((b) => b.mpo_db_spl));
  const effR = appliedCeiling(profile.mpo.right.user_ceiling_db_spl, profile.fitting.right.bands.map((b) => b.mpo_db_spl));
  const activeMpo = Math.min(effL, effR, MAX_MPO_DB_SPL);

  const getEngine = () => {
    if (!engineRef.current) engineRef.current = new AudioPreviewEngine();
    return engineRef.current;
  };

  const currentParams = () => ({
    source,
    bypass,
    simulateLoss,
    masterDb,
    blendPct,
    maskerMode,
    maskerLevel,
    audiogram: profile.audiogram,
    fitting: profile.fitting,
    mpo: {
      left: profile.mpo.left.user_ceiling_db_spl,
      right: profile.mpo.right.user_ceiling_db_spl,
    },
  });

  // Live-update DSP graph whenever any parameter or fitting changes
  useEffect(() => {
    if (playing && engineRef.current) {
      engineRef.current.update(currentParams());
    }
  }, [playing, source, bypass, simulateLoss, masterDb, blendPct, maskerMode, maskerLevel, profile.audiogram, profile.fitting, profile.mpo]);

  // Live level meter polling while running
  useEffect(() => {
    if (!playing) {
      setLevels({ input: -60, output: -60 });
      return;
    }
    const id = window.setInterval(() => {
      if (engineRef.current) setLevels(engineRef.current.getLevelsDbfs());
    }, 80);
    return () => window.clearInterval(id);
  }, [playing]);

  // Clean up on unmount
  useEffect(() => {
    return () => {
      engineRef.current?.dispose();
      engineRef.current = null;
    };
  }, []);

  const togglePlay = async () => {
    const eng = getEngine();
    if (playing) {
      eng.stop();
      setPlaying(false);
      notify("Headphone preview stopped");
    } else {
      try {
        await eng.start(currentParams());
        setPlaying(true);
        notify("Headphone preview started at " + masterDb + " dB (MPO limiter active)");
      } catch (e) {
        notify("Audio preview unavailable: " + (e as Error).message);
      }
    }
  };

  const onAudioFile = async (file: File) => {
    try {
      const name = await getEngine().loadUserAudioFile(file);
      setUserFileName(name);
      setSource("file");
      notify("Loaded audio file: " + name);
    } catch (e) {
      notify("Could not decode audio file: " + (e as Error).message);
    }
  };

  const pct = (dbfs: number) => Math.max(0, Math.min(100, ((dbfs + 60) / 60) * 100));

  return (
    <Panel
      id="section-audio-preview"
      title="Headphone preview"
      subtitle={MICRO_SUBTITLES.headphonePreview}
      meta={"Web Audio 8-band WDRC · MPO " + activeMpo.toFixed(1) + " dB SPL"}
      actions={
        <div className="btn-row">
          <button
            type="button"
            className={playing ? "btn warn small" : "btn primary small"}
            onClick={() => void togglePlay()}
          >
            {playing ? "Stop preview" : "Start preview (-18 dB)"}
          </button>
        </div>
      }
    >
      <p style={{ margin: "0 0 12px", fontSize: 13.5, color: "var(--ink-2)" }}>
        100% offline browser audition with headphones. Starts safely at {SAFE_START_MASTER_DB} dB with a 300 ms ramp-in and hard peak limiter.
      </p>

      <div className="preview-grid">
        <div className="stack">
          <div className="control-row">
            <span className="k">Audition source</span>
            <div className="seg" role="group" aria-label="Audition source">
              {(["speech", "cafe", "music"] as AuditionSource[]).map((s) => (
                <button key={s} type="button" aria-pressed={source === s} onClick={() => setSource(s)}>
                  {SOURCE_LABELS[s]}
                </button>
              ))}
              <button
                type="button"
                aria-pressed={source === "file"}
                onClick={() => {
                  if (userFileName) setSource("file");
                  else audioFileRef.current?.click();
                }}
              >
                {userFileName ? "File" : "Upload…"}
              </button>
            </div>
            <input
              ref={audioFileRef}
              type="file"
              accept="audio/*,.wav,.mp3,.ogg,.m4a"
              hidden
              onChange={(e) => {
                const f = e.target.files?.[0];
                if (f) void onAudioFile(f);
                e.target.value = "";
              }}
            />
            {userFileName && (
              <div className="help" style={{ marginTop: 4 }}>
                File: {userFileName}{" "}
                <button type="button" className="btn small" style={{ marginLeft: 6 }} onClick={() => audioFileRef.current?.click()}>
                  Change
                </button>
              </div>
            )}
          </div>

          <div className="control-row">
            <span className="k">A / B processing</span>
            <div className="seg" role="group" aria-label="A/B bypass">
              <button type="button" aria-pressed={bypass} onClick={() => setBypass(true)}>
                Unaided (Bypass)
              </button>
              <button type="button" aria-pressed={!bypass} onClick={() => setBypass(false)}>
                Solisona NAL-NL2 Fitted
              </button>
            </div>
          </div>

          <div className="control-row">
            <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: 12 }}>
              <div>
                <div className="k">Simulate audiogram hearing loss</div>
                <div style={{ fontSize: 12.5, color: "var(--ink-2)", marginTop: 2 }}>
                  Attenuates L/R bands before processing so normal-hearing listeners can compare Unaided vs Fitted.
                </div>
              </div>
              <Toggle
                label={simulateLoss ? "On" : "Off"}
                pressed={simulateLoss}
                onChange={setSimulateLoss}
              />
            </div>
          </div>
        </div>

        <div className="stack">
          <Slider
            id="preview-master-db"
            label="Headphone level (safety start -18 dB)"
            value={masterDb}
            min={-30}
            max={0}
            step={1}
            unit="dB"
            onChange={setMasterDb}
          />

          <Slider
            id="preview-blend-pct"
            label="Mic / Stream Blend"
            value={blendPct}
            min={0}
            max={100}
            step={5}
            unit="% stream"
            onChange={onUpdateBlend}
          />

          <div className="control-row">
            <span className="k">Tinnitus masker</span>
            <div className="seg" role="group" aria-label="Tinnitus masker mode">
              {([0, 1, 2] as MaskerMode[]).map((m) => (
                <button key={m} type="button" aria-pressed={maskerMode === m} onClick={() => onUpdateMasker(m, maskerLevel)}>
                  {MASKER_LABELS[m]}
                </button>
              ))}
            </div>
          </div>

          {maskerMode !== 0 && (
            <Slider
              id="preview-masker-level"
              label="Masker level"
              value={maskerLevel}
              min={0}
              max={100}
              step={5}
              unit="%"
              onChange={(v) => onUpdateMasker(maskerMode, v)}
            />
          )}

          <div className="preview-meters" aria-label="Preview input and output levels">
            <div className="pm-row">
              <span>IN</span>
              <div className="pm-bar"><i style={{ width: pct(levels.input) + "%" }} /></div>
              <span>{playing ? levels.input.toFixed(0) : "n/a"} dBFS</span>
            </div>
            <div className="pm-row">
              <span>OUT</span>
              <div className="pm-bar"><i className="out" style={{ width: pct(levels.output) + "%" }} /></div>
              <span>{playing ? levels.output.toFixed(0) : "n/a"} dBFS</span>
            </div>
          </div>
        </div>
      </div>
    </Panel>
  );
}
