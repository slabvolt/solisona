import { createContext, useContext } from "react";
import type { GlossaryTermId } from "../content/explainerCopy";

export interface HelpContextValue {
  openGlossary: (termId?: GlossaryTermId, returnFocusTo?: HTMLElement | null) => void;
}

const HelpContext = createContext<HelpContextValue>({
  openGlossary: () => {},
});

export const HelpProvider = HelpContext.Provider;

export function useHelp(): HelpContextValue {
  return useContext(HelpContext);
}
