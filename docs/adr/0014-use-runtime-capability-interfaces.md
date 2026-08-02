# Use runtime capability interfaces

Application Core will be a concrete class whose genuinely variable platform capabilities are supplied through small runtime-polymorphic interfaces, with Windows, macOS, and in-memory test adapters constructed in one platform Composition Root. Concepts remain available for pure value algorithms, but the Core will not become a template graph, and dependencies will not be obtained through globals, hidden singletons, or a Service Locator.
