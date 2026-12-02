# Software System Attributes

## Reliability

- **srs.nfr.3.1** If the process ends while a scene, settings or project file is being saved, reopening shall find either the complete previous version or the complete new version, never a partial file; a first save may leave no file, and failure of the storage device itself is out of scope.
- **srs.nfr.3.2** While autosave is on and its recovery writes succeed, restoring the recovery copy after a crash shall lose no more than the autosave interval set in Preferences of Edit-mode authoring work (srs.fr.15.19); changes made during Play mode are not authoring work, and after a failed recovery write the Editor shall keep the last good copy as stated in srs.fr.15.19.

## Portability

- **srs.nfr.3.3** Games built with Aegis shall run on Windows 11 (x64); other target platforms are out of scope.
