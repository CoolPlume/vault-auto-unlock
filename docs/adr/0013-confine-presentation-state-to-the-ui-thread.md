# Confine presentation state to the UI thread

The shared Presentation Model will be accessed only on the native UI thread and will consume immutable results posted back from background Application Core operations. Window destruction requests cancellation and invalidates outstanding generations so late completions are ignored; the model will not attempt general thread safety through internal mutexes or cross-thread callbacks.
