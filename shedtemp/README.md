# ShedTemp

One temperature in very big digits, live from [Home Assistant](https://www.home-assistant.io). We made it to watch a
pottery shed while the kiln was firing.

Made for Workbench 3.1. Needs an internet connection on the Amiga (`bsdsocket.library`), and an MQTT broker that Home Assistant
uses and that allows connections without a password (keep such a broker inside your own network).

![ShedTemp](../docs/shedtemp.png)

- The zoom gadget fills the screen, and the digits grow with the window. Esc quits.
- It shows `--.-` instead of an old number when nothing new has come for 5 minutes, and connects again by itself.

## Setting up

Copy `ShedTemp.settings.example` to `ShedTemp.settings`, beside the program. Its three lines are the address of the broker,
the topic, and the words under the number.

Then add this to Home Assistant's `automations.yaml`, with your own sensor in both places, and reload the automations:

```yaml
- id: publish_temperature_for_amiga
  alias: Send the temperature to the Amiga
  triggers:
  - trigger: state
    entity_id: sensor.shed_temperature
  actions:
  - action: mqtt.publish
    data:
      topic: pottery_shed/temperature
      retain: true
      payload: "{% set t = states('sensor.shed_temperature') %}{{ '%.1f' | format(t | float) ~ ' ' ~ now().strftime('%H:%M') if t | is_number else 'none' }}"
  mode: queued
```

A steady temperature sends nothing, and would look old after 5 minutes. If your sensor also has something that always changes,
such as air pressure, add it under `entity_id` as well.

The message is only text, `10.9 17:24` or `none`, so anything that can send MQTT can feed it.
