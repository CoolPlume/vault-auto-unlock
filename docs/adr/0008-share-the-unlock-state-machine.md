# Share the Automatic Unlock state machine

The Application Core will own the Automatic Unlock state machine, including polling, timeout, cancellation, retry policy, and outcome mapping. Each platform will provide narrow operations for observing 1Password, submitting the saved password to a verified target, and confirming the resulting state, so platform-specific accessibility code can vary without duplicating the product workflow.
