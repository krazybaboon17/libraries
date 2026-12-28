# online

Games and programs that talk to each other over a network, for [Kurz](https://kurz-lang.github.io/kurz/): one is the host, and up to 256 others join it.

```
kurz install online
```

```
use online

# The host
host := host_online(7777)
print("Join {own_address()}")
...
for event in host.events():             # for every picture of the game
    if event.kind == "joined": print("Player {event.from} is here")
    if event.kind == "message": host.send_fast("{event.from} {event.words}")

# A player
game := join_online("192.168.1.5", 7777)
...
for event in game.events(): ...         # "joined" when the host answers
game.send_fast("{hero.x} {hero.y}")
```

| Function | Does |
|---|---|
| `host_online(port = 7777, most_players = 16)` | Waits for others at this port |
| `join_online(address, port = 7777)` | Joins a host, without waiting: the event `"joined"` comes when it answers, `"left"` if nobody does within 10 seconds or there is no room |
| `online.events()` | What happened since the last call, each with `.kind` (`"joined"`, `"left"`, `"message"`), `.from` (the number of the player, 0 for the host) and `.words`. It also does the work, so call it for every picture; after 10 seconds without it, the others think that you left |
| `online.send(words, to = 0)` | A message that arrives, and in order, up to a million bytes. A host sends to one player or to all; a player sends to the host |
| `online.send_fast(words, to = 0)` | For what is sent many times a second, such as places: it may get lost, and an old one never comes after a newer one. Up to 1100 bytes |
| `online.players`, `online.delay(player)` | Who is there, and how many seconds a message needs there and back |
| `online.remove(player)`, `online.close()` | Sends a player away, and ends it |
| `own_address()` | The address of this computer in its own network |
| `SmoothPlace()` | Moves another player smoothly between the places that arrive: `at.put(x, y)`, `at.move(seconds)`, `at.x`, `at.y` |

**Good to know**

- On a home network, others join the address from `own_address()`. Windows asks once whether the program may use the network. From the internet, the router of the host must send the port (UDP) to its computer, or the host runs on a server.
- Messages are **not encrypted**: do not send passwords or anything private.
- Players can cheat by changing their program. Let the host decide what counts, such as who was hit, and check what players send.
- It uses IPv4 addresses.

[example.kurz](example.kurz) is a small chat.
