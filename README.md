# Etabli


## Fenêtre native

Importez `etabli.native_window` depuis une cible liée à `etabli`.
Créez la fenêtre et traitez ses événements sur le même thread. `waitEvent()`
attend un événement, tandis que `pollEvent()` renvoie une valeur vide si
aucun événement n'est disponible. La destruction de `NativeWindow` ferme la
fenêtre. Traitez `WindowEvent::Type::closeRequested` pour quitter la boucle.

```sh
cmake --build build-debug --target etabli_native_window
./build-debug/etabli_native_window
```

La démonstration accepte aussi `x11`, `wayland` ou `win32` en argument
pour forcer le backend. Sous Linux, la sélection automatique essaie Wayland
si la session le signale, avec repli vers X11 si `DISPLAY` est défini.
La compilation Linux requiert les paquets de développement XCB et Wayland,
`wayland-protocols` et `wayland-scanner`.

Les poignées exposées par `handles()` sont empruntées à la fenêtre.
Sous X11, `connection` est un `xcb_connection_t*` et `x11Window` contient
l'identifiant X11. Sous Wayland, `connection` et `window` désignent
respectivement le `wl_display` et la `wl_surface`. Sous Win32, ces deux
champs contiennent le `HINSTANCE` et le `HWND`.

La boucle d'exemple est dans [NativeWindowMain.cpp](examples/NativeWindowMain.cpp).
