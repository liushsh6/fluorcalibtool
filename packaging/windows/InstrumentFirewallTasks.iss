; Network choices shared by the Full and Lite Windows installers.
[Tasks]
Name: "firewallprivate"; Description: "Allow instrument communication on private networks (local subnet only)"; GroupDescription: "Instrument network access:"
Name: "firewallpublic"; Description: "Also allow instrument communication on public networks (local subnet only; trusted direct connection)"; GroupDescription: "Instrument network access:"; Flags: unchecked
