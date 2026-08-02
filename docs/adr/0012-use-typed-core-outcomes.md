# Use typed Core outcomes

Application Core methods will return strongly typed outcomes and errors, using value types such as `std::expected` rather than integer exit codes, status strings, localized text, or direct side effects. Presentation and CLI adapters will map those values to user-facing text, stable exit codes, and Last Result strings, while optional platform diagnostics may retain native error codes and must never contain the saved password.
