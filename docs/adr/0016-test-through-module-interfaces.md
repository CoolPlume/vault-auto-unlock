# Test through module interfaces

Behavior tests will exercise the Application Core and Presentation Model interfaces with in-memory adapters and virtual time, while shared contract suites verify platform storage adapters and focused integration tests cover native facilities. Once an interface test replaces the value of a shallow internal test, the old test will be removed rather than layered underneath, keeping tests stable across internal refactors.
