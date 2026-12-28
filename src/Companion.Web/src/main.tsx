import { StrictMode } from "react";
import { createRoot } from "react-dom/client";
import { App } from "./app/App";
import { applyTheme, loadTheme } from "./features/hub/theme";
import "./styles/themes.css";
import "./styles/global.css";

applyTheme(loadTheme());
const root = document.getElementById("root");
if (!root) throw new Error("Missing application root.");
createRoot(root).render(
    <StrictMode>
        <App />
    </StrictMode>,
);
