// Included by CPack inside [Code]. Use Windows Firewall's native COM API
// rather than parsing localized netsh output or changing global settings.
const
  FirewallEdition = '{#FluorFirewallEdition}';
  FirewallPrivate = 2; // NET_FW_PROFILE2_PRIVATE
  FirewallPublic = 4;  // NET_FW_PROFILE2_PUBLIC
  FirewallInbound = 1; // NET_FW_RULE_DIR_IN
  FirewallAllow = 1;   // NET_FW_ACTION_ALLOW
  FirewallTcp = 6;     // NET_FW_IP_PROTOCOL_TCP
  FirewallUdp = 17;    // NET_FW_IP_PROTOCOL_UDP

function FirewallRuleName(ProtocolName: String; Port: Integer): String;
begin
  Result := FirewallEdition + '.Installer.' + ProtocolName + '.' + IntToStr(Port);
end;

function RemoveFirewallRule(RuleName: String): Boolean;
var
  Policy, Rules: Variant;
begin
  Result := False;
  try
    Policy := CreateOleObject('HNetCfg.FwPolicy2');
    Rules := Policy.Rules;
    // INetFwRules.Remove is a no-op if the named rule does not exist.
    Rules.Remove(RuleName);
    Log('Firewall: removed (if present) ' + RuleName);
    Result := True;
  except
    Log('Firewall: remove failed for ' + RuleName + ': ' + GetExceptionMessage);
  end;
end;

function RemoveInstallerFirewallRules: Boolean;
var
  TcpRemoved, UdpRemoved: Boolean;
begin
  // Attempt both independently even if one fails. Only installer-owned names
  // are removed; manual rules and the other edition remain untouched.
  TcpRemoved := RemoveFirewallRule(FirewallRuleName('TCP', 10087));
  UdpRemoved := RemoveFirewallRule(FirewallRuleName('UDP', 10089));
  Result := TcpRemoved and UdpRemoved;
end;

procedure AddFirewallRule(Rules: Variant; RuleName, AppPath: String;
  Protocol, Port, Profiles: Integer);
var
  Rule: Variant;
begin
  Rule := CreateOleObject('HNetCfg.FWRule');
  Rule.Name := RuleName;
  Rule.Description := 'Instrument communication (installer managed, local subnet only)';
  Rule.Grouping := FirewallEdition + ' - Instrument network access';
  Rule.ApplicationName := AppPath;
  // Protocol must be set before ports.
  Rule.Protocol := Protocol;
  Rule.LocalPorts := IntToStr(Port);
  Rule.RemoteAddresses := 'LocalSubnet';
  Rule.Direction := FirewallInbound;
  Rule.Action := FirewallAllow;
  Rule.Profiles := Profiles;
  Rule.EdgeTraversal := False;
  Rule.Enabled := True;
  Rules.Add(Rule);
  Log('Firewall: added ' + RuleName + ' profiles=' + IntToStr(Profiles) +
    ' application=' + AppPath);
end;

procedure FirewallSetupWarning(MessageText: String);
begin
  Log('Firewall: WARNING: ' + MessageText);
  // Silent installations still record the warning in the setup log.
  if not WizardSilent then
    SuppressibleMsgBox(MessageText, mbInformation, MB_OK, IDOK);
end;

<event('CurStepChanged')>
procedure ConfigureInstrumentFirewall(CurStep: TSetupStep);
var
  Policy, Rules: Variant;
  Profiles: Integer;
  AppPath, Failure: String;
begin
  if CurStep <> ssPostInstall then
    Exit;

  Profiles := 0;
  if WizardIsTaskSelected('firewallprivate') then
    Profiles := Profiles or FirewallPrivate;
  if WizardIsTaskSelected('firewallpublic') then
    Profiles := Profiles or FirewallPublic;

  AppPath := ExpandConstant('{app}\bin\' + FirewallEdition + '.exe');
  if (Profiles <> 0) and not FileExists(AppPath) then
  begin
    FirewallSetupWarning('Firewall rules were not updated because the installed executable was not found. Please complete installation and contact your administrator.');
    Exit;
  end;

  // Replace our two rules on upgrade/reinstall, including path and profile
  // changes. No selected tasks means remove them instead of opening traffic.
  if not RemoveInstallerFirewallRules then
  begin
    FirewallSetupWarning('Could not remove previous installer firewall rules. No new rules were added. Please ask your administrator to check the existing rules.');
    Exit;
  end;
  if Profiles = 0 then
    Exit;

  try
    Policy := CreateOleObject('HNetCfg.FwPolicy2');
    Rules := Policy.Rules;
    AddFirewallRule(Rules, FirewallRuleName('UDP', 10089), AppPath,
      FirewallUdp, 10089, Profiles);
    AddFirewallRule(Rules, FirewallRuleName('TCP', 10087), AppPath,
      FirewallTcp, 10087, Profiles);
  except
    Failure := GetExceptionMessage;
    // Avoid leaving only half of the new rule pair after an error.
    if not RemoveInstallerFirewallRules then
      Failure := Failure + ' (cleanup was incomplete)';
    FirewallSetupWarning('Instrument firewall rules could not be configured. The application is installed; ask your administrator to configure UDP 10089 and TCP 10087. ' + Failure);
    Exit;
  end;

  // A local rule's successful creation is not proof it is effective on the
  // current network (Group Policy or block-all-inbound can override it).
  try
    if Policy.LocalPolicyModifyState <> 0 then
      FirewallSetupWarning('Windows policy may prevent the instrument rules from taking effect on the current network. Contact your network administrator if the instrument cannot connect.');
  except
    Log('Firewall: unable to query effective policy: ' + GetExceptionMessage);
  end;
end;

<event('CurUninstallStepChanged')>
procedure CleanupInstrumentFirewall(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    if not RemoveInstallerFirewallRules then
    begin
      Log('Firewall: WARNING: uninstall firewall cleanup failed');
      if not UninstallSilent then
        SuppressibleMsgBox('The application will be uninstalled, but its firewall rules could not be removed. Please ask your administrator to remove the two ' +
          FirewallEdition + '.Installer rules.', mbInformation, MB_OK, IDOK);
    end;
end;
