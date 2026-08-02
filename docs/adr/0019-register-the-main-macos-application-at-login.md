# Register the Main macOS Application at Login

The macOS startup adapter will use `SMAppService.mainApp` to register the main application as a user-controlled login item. It will expose the operating system's actual registration and authorization status to the shared Core and provide a route to the Login Items pane when user approval is required.

The application will not introduce a separate `LaunchAgent`, login-item helper bundle, daemon, or privileged background process for this behavior. The main application will decide from shared settings whether login launch should perform automatic unlock, remain resident, or both.
