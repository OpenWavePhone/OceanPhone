#!/usr/bin/env python3
import json
import sys
import warnings

from gi.repository import Gio, GLib

NAME = 'org.ofono'
MODEM_PATH = '/ril_0'
CALL_PATH = MODEM_PATH + '/voicecall01'
MANAGER = NAME + '.Manager'
NETWORK = NAME + '.NetworkRegistration'
CALLS = NAME + '.VoiceCallManager'
CALL = NAME + '.VoiceCall'
HISTORY = 'org.openwave.CallHistory'

INTROSPECTION = '''<node>
  <interface name="org.ofono.Manager">
    <method name="GetModems"><arg type="a(oa{sv})" direction="out"/></method>
  </interface>
  <interface name="org.ofono.NetworkRegistration">
    <method name="GetProperties"><arg type="a{sv}" direction="out"/></method>
  </interface>
  <interface name="org.ofono.VoiceCallManager">
    <method name="GetCalls"><arg type="a(oa{sv})" direction="out"/></method>
    <method name="Dial">
      <arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="o" direction="out"/>
    </method>
    <method name="HangupAll"/>
    <method name="SendTones"><arg type="s" direction="in"/></method>
  </interface>
  <interface name="org.ofono.VoiceCall">
    <method name="Answer"/>
    <method name="Hangup"/>
  </interface>
  <interface name="org.openwave.CallHistory">
    <method name="List"><arg type="a(ussxu)" direction="out"/></method>
    <method name="Delete"><arg type="au" direction="in"/></method>
    <signal name="Changed"/>
  </interface>
</node>'''

state = {'status': 'registered', 'call': None, 'refuse': False, 'stuck': False, 'line': '5557654321', 'history': [], 'denied': False}
log = []
pending = []


def call_properties():
    return {'State': GLib.Variant('s', state['call']),
            'LineIdentification': GLib.Variant('s', state['line'])}


def set_call(connection, value, line=None):
    if line is not None:
        state['line'] = line
    previous = state['call']
    state['call'] = value
    if previous is None and value is not None:
        connection.emit_signal(None, MODEM_PATH, CALLS, 'CallAdded',
                               GLib.Variant('(oa{sv})', (CALL_PATH, call_properties())))
    elif previous is not None and value is None:
        connection.emit_signal(None, MODEM_PATH, CALLS, 'CallRemoved', GLib.Variant('(o)', (CALL_PATH,)))
    elif previous != value:
        connection.emit_signal(None, CALL_PATH, CALL, 'PropertyChanged',
                               GLib.Variant('(sv)', ('State', GLib.Variant('s', value))))


def method(connection, sender, path, interface, name, parameters, invocation):
    if interface == HISTORY:
        if state['denied']:
            invocation.return_dbus_error(HISTORY + '.Error.Denied', 'no')
        elif name == 'List':
            invocation.return_value(GLib.Variant('(a(ussxu))', ([tuple(call) for call in state['history']],)))
        else:
            ids = parameters.unpack()[0]
            log.append('delete ' + ' '.join(str(value) for value in ids))
            state['history'] = [call for call in state['history'] if call[0] not in ids]
            invocation.return_value(None)
            connection.emit_signal(None, '/', HISTORY, 'Changed', None)
    elif name == 'GetModems':
        invocation.return_value(GLib.Variant('(a(oa{sv}))', ([(MODEM_PATH, {})],)))
    elif name == 'GetProperties':
        invocation.return_value(GLib.Variant('(a{sv})', ({
            'Status': GLib.Variant('s', state['status']),
            'Name': GLib.Variant('s', 'Test Operator')},)))
    elif name == 'GetCalls':
        calls = [(CALL_PATH, call_properties())] if state['call'] else []
        invocation.return_value(GLib.Variant('(a(oa{sv}))', (calls,)))
    elif name == 'Dial':
        number = parameters.unpack()[0]
        log.append('dial ' + number)
        if state['stuck']:
            pending.append(invocation)
        elif state['refuse']:
            invocation.return_dbus_error(NAME + '.Error.Failed', 'refused')
        else:
            set_call(connection, 'dialing')
            invocation.return_value(GLib.Variant('(o)', (CALL_PATH,)))
    elif name == 'Answer':
        log.append('answer')
        set_call(connection, 'active')
        invocation.return_value(None)
    elif name == 'Hangup':
        log.append('end')
        set_call(connection, None)
        invocation.return_value(None)
    elif name == 'SendTones':
        log.append('tone ' + parameters.unpack()[0])
        invocation.return_value(None)
    else:
        if pending:
            invocation.return_dbus_error(NAME + '.Error.InProgress', 'busy')
            return
        log.append('hangup')
        set_call(connection, None)
        invocation.return_value(None)


def command(source, condition, context):
    connection, loop = context
    line = source.readline()
    if not line:
        loop.quit()
        return False
    if line.strip() == 'report':
        print(json.dumps(log), flush=True)
        return True
    values = json.loads(line)
    if values.pop('finish', False):
        state['stuck'] = False
        set_call(connection, 'dialing')
        pending.pop().return_value(GLib.Variant('(o)', (CALL_PATH,)))
    if 'call' in values:
        set_call(connection, values.pop('call'), values.pop('line', None))
    state.update(values)
    if 'history' in values:
        connection.emit_signal(None, '/', HISTORY, 'Changed', None)
    if 'status' in values:
        connection.emit_signal(None, MODEM_PATH, NETWORK, 'PropertyChanged',
                               GLib.Variant('(sv)', ('Status', GLib.Variant('s', values['status']))))
    connection.flush_sync(None)
    print('ok', flush=True)
    return True


def main():
    if len(sys.argv) > 1:
        state.update(json.loads(sys.argv[1]))
    warnings.filterwarnings('ignore', category=DeprecationWarning)
    connection = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    node = Gio.DBusNodeInfo.new_for_xml(INTROSPECTION)
    connection.register_object('/', node.interfaces[0], method, None, None)
    connection.register_object(MODEM_PATH, node.interfaces[1], method, None, None)
    connection.register_object(MODEM_PATH, node.interfaces[2], method, None, None)
    connection.register_object(CALL_PATH, node.interfaces[3], method, None, None)
    connection.register_object('/', node.interfaces[4], method, None, None)
    loop = GLib.MainLoop()
    Gio.bus_own_name_on_connection(connection, NAME, Gio.BusNameOwnerFlags.NONE,
                                   lambda *_: print('ready', flush=True), lambda *_: loop.quit())
    GLib.io_add_watch(sys.stdin, GLib.PRIORITY_DEFAULT, GLib.IOCondition.IN | GLib.IOCondition.HUP,
                      command, (connection, loop))
    loop.run()


if __name__ == '__main__':
    main()
