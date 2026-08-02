# Share the settings schema, not its storage location

Windows and macOS will use the same Settings model, validation, serialization, and migration rules, but each storage adapter will select a platform-appropriate writable location. Windows retains `settings.ini` beside the executable, while macOS uses the user Application Support directory because a signed application bundle is a read-only artifact whose modification would invalidate its signature.
