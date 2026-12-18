# PAVILLON — natural amplifier (VST3)
© Big Mah

Amplificateur de densité : signal doublé (AMOUNT, courbe douce, ~+6 dB max) → Vari-Mu à genou doux (seuil −9 dBFS interne) →
saturation harmonique (SOFT / TONE LOW-MID-HIGH / ROUND / SILK) → soft clipper → hard clipper → sortie (auto-gain + Output).
WIDE : overlay side-only (la somme mono reste identique), indépendant de l'AMOUNT. Défaut = IMAGER (Ozone-like) : width +15 % + stéréoïsation 50 %, basses (< 250 Hz) laissées au centre. Panneau debug (WideDebug.h, `PAVILLON_WIDE_DEBUG`) : à retirer avant commercialisation.

## Build (Linux x86_64)
    scripts/build-linux.sh        # cmake + ninja, JUCE 8.0.8 téléchargé (ou PAVILLON_JUCE_DIR)
    scripts/package-linux.sh      # -> dist/PAVILLON-<version>-linux-x86_64.tar.gz (VST3 + install.sh)
Test DSP hors ligne : cible `PavillonTest`. macOS : `.github/workflows/build.yml` (non testé) produit le .pkg. Windows : à venir.
