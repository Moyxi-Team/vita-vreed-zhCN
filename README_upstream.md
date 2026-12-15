# Vreed

**Development version: 00.14 — PDF touch overhaul.** Pinch to zoom around the fingers' midpoint, move two fingers together to reposition the page, or double-tap to zoom at a point and back out. A single finger pans in both directions while zoomed, with bounded inertial scrolling on release. After pinching, lift one finger and continue dragging with the other. Touch again to stop motion. At base zoom, horizontal swipes change pages; zoomed drags and scrolling past the page edges do not. A bottom touch bar provides **Prev / − / Fit / + / Next**, including page changes while zoomed. Edge single taps wait briefly to distinguish a double tap. X still toggles whole-page/width fit; L/R still changes pages. Existing EPUB gestures are retained.

Since 00.13, Vreed starts in **English** by default, including after upgrading without a language preference. From the library, press **Triangle → Language / Langue → Cross** to switch to **Français**. The change applies immediately and persists across restarts. Select **Langue / Language** again to return to English. Reading controls, settings, directory browsing and Vreed's own errors follow the chosen language; book contents/titles and dependency diagnostic details are not translated.

Since 00.12, the main library offers **Triangle → Choose books folder** (Français: **Choisir le dossier des livres**). Browse folders and select **Select this folder**. **Other storage** lists Vita mount points, including ux0 and uma0. The selected folder is saved for future launches and applies to both EPUB and PDF files. **Restore default folder** restores `ux0:/data/VitaReader/books/`; **Refresh books** rescans the current folder. Circle returns from the folder selector; Triangle closes the menu. Touch selects a row and a second tap opens it; L/R jumps eight entries.

A native EPUB and PDF reader for homebrew-enabled **PS Vita** systems. Browse a bookshelf, read on warm paper or a true-black OLED theme, and keep your place with a bookmark ribbon.

Since 00.11, PDF navigation uses immediate page changes, reuses recently rendered pages, and supports swipe/tap page turns plus vertical touch panning. Landscape PDFs use almost the full screen width by default; Cross switches to whole-page fit. Portrait sizing is unchanged. The published 00.10 beta remains available in Releases; newer development builds are provided through Actions.

The [00.14 build](https://github.com/ocelot-oss/Vreed/actions/runs/44970915038) passed all eleven portable suites and native Vita packaging. Its VPK and complete sources are available in that run's temporary artifacts. PDF touch logic and camera math are regression-tested; real Vita touch comfort, frame pacing and uncached page-render latency still require device feedback.

## Download and install

1. Open [Releases](https://github.com/ocelot-oss/Vreed/releases) and download **Vreed.vpk** from the 00.10 beta release.
2. Copy the VPK to your Vita and install it with **VitaShell**.
3. Launch Vreed once. It creates `ux0:/data/VitaReader/books/` automatically.
4. Copy your `.epub` and `.pdf` files into that directory using VitaShell USB or FTP, then press **Triangle → Refresh books** in the library (Français: **Actualiser les livres**). From 00.12, the same menu also lets you choose another folder.

Updates retain the title ID `VITARD001` and the existing `ux0:/data/VitaReader/` data directory, preserving books, settings and saved positions. The legacy directory name is intentional. Discovery scans the top level of the books directory, supports case-insensitive extensions and is limited to 512 files.

## Reading

- **BOOK:** warm paper, page curl, a running title and a bookmark ribbon; one page or a two-page spread in landscape.
- **CLEAN:** an off-white page with generous margins.
- **OLED NIGHT:** a true-black background with subdued text.
- **Portrait:** press **Triangle → Orientation → Portrait right / Portrait left** (Français: **Vertical droite / Vertical gauche**), then rotate the Vita. EPUB text reflows into a 544×960 single page; PDF pages keep their original layout. Touch and directional controls follow the orientation. L/R keep their previous/next roles. Returning to horizontal restores your spread preference.
- **Fonts:** System, Serif, Sans and Mono, with adjustable size, spacing and margins. Wrapped body paragraphs are justified; headings and final paragraph lines remain left-aligned.
- **PDF:** landscape starts in width-fit with narrow margins; portrait starts in page-fit. Pinch or double-tap to zoom, then drag in either direction with inertial scrolling. At base zoom, horizontal swipes and side taps change pages. The bottom **Prev / − / Fit / + / Next** bar also works while zoomed. **Cross** toggles page/width fit; **Up/Down** pans. Page turns are immediate, and a bounded cache reuses up to three recent page rasters. PDFs retain their original fonts and illustrations.

The library shows colored book spines, moving mascot poses and an opening-book animation. Original music by the project author plays in the library and fades when reading begins. Page sounds, animation style and volume are adjustable.

## Controls

| Control | Library | Reader |
|---|---|---|
| D-pad / left stick | Select a book | Previous/next page; Up/Down pans PDFs |
| Cross | Open the selected book | Toggle PDF zoom; confirm page selection |
| Circle | Dismiss an error | Close an overlay, or save and return to the library |
| L / R | — | Previous / next page or spread; adjust a setting |
| L + R together | — | Open the whole-book page chooser |
| Triangle | Open / close library options (00.12) | Open / close reading settings |
| Square | — | Save / move / retract the BOOK bookmark |
| Front touch | Tap to select, tap again to open | Swipe to turn pages; drag the page chooser slider |
| START | Quit | — |

In reading settings, Up/Down selects a row and Left/Right changes its value. Settings apply immediately and persist across launches. In portrait, directional controls follow the rotated page. The page chooser moves one page with Left/Right or ten with Up/Down; Cross confirms and Circle cancels.

## Bookmarks and screenshots

Square pulls the BOOK ribbon and saves an explicit resume point, with a confirmation chime after successful storage. That point survives further navigation and application restarts. Square on the marked page retracts it and restores automatic resume; Square elsewhere moves it. Only the right-hand ribbon appears in a spread, while the saved position identifies the spread's first page.

**Bookmark screenshot is disabled by default** (Français: **Capture sur signet**). Enable it in reading settings to save a PNG when placing a bookmark. Captures go into `ux0:/data/Vreed/screenshots/`, created automatically: 960×544 in landscape, or upright 544×960 in portrait. Existing captures are retained when a bookmark is removed. A screenshot failure does not discard a successfully saved bookmark.

Without an explicit bookmark, Vreed saves progress after navigation, setting changes and returning to the library. EPUB positions retain a text anchor across typography and orientation changes. Changing a book's contents can still move its resumed position.

## Supported formats and limits

EPUB supports chapter navigation, justified text and embedded PNG/JPEG illustrations. SVG, GIF/WebP, CSS backgrounds and full browser-style EPUB layout are not supported. PDF rendering uses MuPDF; password-protected PDFs are not supported. Highlighting, annotations, search and cover thumbnails are not implemented.

Please report problems through [Issues](https://github.com/ocelot-oss/Vreed/issues), including your Vita model, Vreed version, book format and steps to reproduce. See the [portrait device checklist](docs/DEVICE_REVIEW_7.md) and [validation record](docs/VALIDATION.md) for checks still requiring hardware feedback.

## Build and sources

Vreed is C++17 with VitaSDK and vita2d, with libarchive/Expat for EPUB and MuPDF for PDF. No browser runtime is used. See [build instructions](docs/BUILD.md) and [architecture](docs/ARCHITECTURE.md).

Each release includes **Vreed-Sources.tar.gz**, containing the corresponding application sources, build recipes, pinned MuPDF engine and dependencies. Use that archive for the exact sources accompanying a VPK. GitHub's automatically generated source ZIP alone does not include the downloaded MuPDF dependency tree. Actions artifacts are temporary; published release assets provide the downloads for users.

## License and credits

Vreed is distributed under **AGPL-3.0-or-later**. See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md). MuPDF is from Artifex; the patched vita2d font renderer retains its MIT license, and DejaVu fonts retain their original license.

“Mascot's Library Visit” is original music by the project author, included with their permission. The Vreed mascot and branding were supplied by the project author; additional mascot poses and the transparent library logo were prepared with image generation tools. Asset provenance is documented in `assets/branding/` and `assets/audio/`.

## Musique personnalisée et gestes PDF

Dans la bibliothèque, appuyez sur Triangle puis choisissez **Choisir la musique de fond (WAV)**.
Parcourez les dossiers et sélectionnez votre fichier. Le choix est conservé au redémarrage.
L'entrée **Musique par défaut** rétablit la piste fournie. Si le fichier choisi a été déplacé
ou supprimé, l'application utilise la musique par défaut.

Format accepté : WAV PCM stéréo, 16 bits, 48 000 Hz. Pour convertir un morceau :

```sh
ffmpeg -i mon-morceau.mp3 -ac 2 -ar 48000 -c:a pcm_s16le ma-musique.wav
```

Dans un PDF, pincez avec deux doigts pour zoomer jusqu'à quatre fois la taille d'affichage.
Glissez un doigt pour parcourir la page ; en zoom, le déplacement fonctionne aussi horizontalement.
Le déplacement se prolonge brièvement avec de l'inertie, puis s'arrête aux limites de la page.
Un double toucher zoome sur le point visé ou revient au zoom de base. La touche Croix alterne entre page entière et largeur.
La barre tactile **Préc. / − / Page / + / Suiv.** et les gâchettes permettent de changer de page même en zoom.
Au zoom de base, un swipe horizontal ou un tap latéral permet aussi de naviguer ; le tap attend 300 ms pour reconnaître un éventuel double toucher.
