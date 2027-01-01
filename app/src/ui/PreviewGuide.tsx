import { PREVIEW_GUIDE, type AppScreenId } from "../content/explainerCopy";

export function openLiveAudio(jumpToTarget: (screen: AppScreenId, targetId: string) => void) {
  jumpToTarget("fitting", "section-audio-preview");
}

export function PreviewGuide() {
  const [first, second, third] = PREVIEW_GUIDE.steps;
  return (
    <div className="preview-guide">
      <ol className="preview-guide-steps" role="list" aria-label="How to listen to the preview">
        <li>
          <span className="preview-guide-number" aria-hidden="true">1</span>
          <span><strong>{first.title}</strong> {first.detail}</span>
        </li>
        <li>
          <span className="preview-guide-number" aria-hidden="true">2</span>
          <span><strong>{second.title}</strong> {second.detail}</span>
        </li>
        <li>
          <span className="preview-guide-number" aria-hidden="true">3</span>
          <span><strong>{third.title}</strong> {third.detail}</span>
        </li>
      </ol>
      <p className="preview-guide-note">{PREVIEW_GUIDE.note}</p>
    </div>
  );
}
