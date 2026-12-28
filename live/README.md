# live

Web pages in [Kurz](https://kurz-lang.github.io/kurz/) that change without loading again, and without JavaScript of your own. It needs a Kurz newer than 0.0.21.

```
kurz install live
```

```
use live

names: [text] = []

home(request) = live_page("Guests", """
<ul id="names">{names.map(n => "<li>{escape_html(n)}</li>").join("")}</ul>
<form action="/names" method="post" data-live><input name="name"> <button>Add</button> <p data-problem></p></form>
""", "/news")

add(request) =
    name := request.form.get("name", "")
    if not name: fail(422, "Write a name")
    names.add(name)
    publish("names", "<li data-add=\"names\">{escape_html(name)}</li>")
    page("")

serve(8000, {
    "GET /" = home
    "GET /news" = request => listen("names")
    "POST /names" = add
})
```

Open it in two windows: a name that is added in one appears in both. [example.kurz](example.kurz) is a chat with a search.

| Function | Gives |
|---|---|
| `live_page(title, body, address = "", head = "")` | A page as the answer to a request. `address` is your route that answers with `listen(channel)`; `head` is for your own style |
| `live_script()` | Only the script, for the end of a page that you write yourself. Give its body `data-live-from="/news"` to listen |

`listen(channel)` and `publish(channel, text)` are built into Kurz.

## Pieces of a page

What you publish, and what a form gets as its answer (`page(html)`), is one or more pieces of HTML. Each finds its own place:

| Piece | What it does |
|---|---|
| `<p id="total">12</p>` | Replaces the element with the same id |
| `<li id="m7" data-add="list">Tea</li>` | Is added at the end of the element with the id `list`, or replaces `m7` if that is there already |
| `<li id="m7" data-remove></li>` | Takes `m7` away |

## Forms

| Form | What it does |
|---|---|
| `<form action="/say" method="post" data-live>` | Is sent without loading the page again, and emptied when it worked. If your function calls `fail(422, "why")`, the reason is shown in the form's `<p data-problem></p>`. `redirect(address)` opens that page |
| `<form action="/search" data-live="typing">` | Is sent while someone types, for a search |

A form with `data-confirm="Remove it?"` asks first, also without `data-live`.

## Drag and drop

```html
<ul id="todo" data-sort="/move/todo">
<li id="task1" tabindex="0"><span data-handle>::</span> Buy tea</li>
</ul>
```

The items of a list with `data-sort` can be dragged, also to another such list. The address gets a form with `moved`, the id of the item, and `order`, the ids of the whole list with commas between them. If your function fails, the item goes back and the reason is shown. On a phone an item is dragged by its part with `data-handle`, because a finger on the rest scrolls the page. With `tabindex="0"`, Alt and an arrow key move it too. The [team board](https://github.com/kurz-lang/examples/tree/main/team_board) does all this.

## Good to know

- Put text from users into a page only with `escape_html(text)`, also in what you publish.
- After a break in the connection, and when someone comes back to the tab, the page asks for itself again and takes over what changed. So keep what matters where your page can show it, such as in a table, and give what changes an id. Forms are left alone, because someone may be writing in them.
- Everyone who may open the address hears its channel. If not everyone should, check the cookie before `listen`.
