# Braise — tranche tout-en-un voix & guitare (VST3)

## Obtenir le .vst3

**Option A, sans rien installer (GitHub)**
1. Crée un dépôt GitHub et pousse ce dossier dedans.
2. Onglet **Actions** : le build « Build Braise (Windows VST3) » se lance tout seul (~10 min).
3. Télécharge l'artefact **Braise-Windows-x64**. Il contient `Braise.vst3`, `Braise.exe` (version autonome) et `installer.bat`.

**Option B, en local**
Il faut Visual Studio 2022 (charge de travail « Développement Desktop C++ »), CMake et Git.
Double-clic sur `build.bat` : le résultat arrive dans `out\`.

## Installer dans Reaper
1. Double-clic sur `installer.bat` (accepte la demande admin). Il copie le plugin dans `C:\Program Files\Common Files\VST3`.
2. Dans Reaper : **Options > Preferences > Plug-ins > VST > Re-scan**.
3. Bouton **FX** de la piste, puis cherche **Braise**.

## Mode d'emploi (pour le musicien)
1. Choisis la **Source** :
   - **Voix + Guitare** : un seul micro pour tout.
   - **Voix seule** ou **Guitare seule** : si tu enregistres en deux fois, mets un Braise sur chaque piste.
2. Choisis un **Preset**.
3. Clique sur **AUTO**, puis joue et chante normalement pendant 5 secondes. L'entrée, le gate et le compresseur se règlent tout seuls.
4. Dose la **Reverb** et l'**Écho** à l'oreille.

Astuces :
- Survole n'importe quel bouton : la barre du bas explique à quoi il sert.
- Double-clic sur un potard pour le remettre à sa valeur par défaut.
- **EXPERT** affiche les réglages fins : mix du compresseur, temps et retour de l'écho, taille et tonalité de la reverb.
- La LED **CLIP** s'allume si ça sature. Laisse le **Limiteur** allumé.

## Chaîne de traitement
Entrée → Gate → Coupe-bas → EQ 3 bandes (fréquences selon la source) → De-esser → Compresseur (Doux / Voix pop / Punch guitare / Lissé live) → Chaleur → Écho → Reverb (Chambre / Salle / Plate / Église / Spring) → Sortie → Limiteur.

Projet : JUCE 8.0.9, C++17, CMake.
