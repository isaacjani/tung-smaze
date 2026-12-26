Put the three game assets from your original project in this folder:

  Tung.obj
  ambience.mp3
  jumpscare.mp3

The game also requires DejaVuSansMono.ttf, which is already included here.

If Tung.obj is too large for ordinary Git, track it with Git LFS:
  git lfs install
  git lfs track "assets/Tung.obj"
  git add .gitattributes assets/Tung.obj

The GitHub Actions release workflow checks out Git LFS objects before building.
