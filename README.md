# PAVILLON — natural amplifier (VST3)
© Big Mah

Amplificateur de densité : signal doublé dosé par un potentiomètre → Vari-Mu progressif (seuil −6 dBFS) →
saturation harmonique (SOFT / TONE LOW-MID-HIGH / ROUND / SILK) → soft clipper → hard clipper → sortie (auto-gain + Output).
WIDE : déphasage dépendant de la fréquence (allpass) sur la copie uniquement.

## Build (Linux x86_64)
    scripts/build-linux.sh        # cmake + ninja, JUCE 8.0.8 téléchargé (ou PAVILLON_JUCE_DIR)
    scripts/package-linux.sh      # -> dist/PAVILLON-<version>-linux-x86_64.tar.gz (VST3 + install.sh)
Test DSP hors ligne : cible `PavillonTest`. macOS : `.github/workflows/build.yml` (non testé) produit le .pkg. Windows : à venir.
