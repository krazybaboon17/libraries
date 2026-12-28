# pages

The look and the parts of web pages in [Kurz](https://kurz-lang.github.io/kurz/): a menu, cards, forms, tables and charts, for light and dark screens and for phones.

```
kurz install pages
```

```
use pages

home(request) = styled_page("Shop", side_by_side([
    card("What we have", data_table(["Name", "Price"], [["Tea", "2.50"], ["Cake", "4.00"]])),
    card("Sold", bar_chart(["Tea", "Cake"], [14.0, 9.0]))
]), {"Shop" = "/", "Orders" = "/orders"})

serve(8000, {"GET /" = home})
```

Each part is text with HTML, so parts are joined with `+` and put inside each other. What you give a part, such as a name from a user, is made safe by itself. Only the inputs called `html` are taken as they are, because they hold other parts: never put text from users there without `escape_html(text)`.

| Function | Gives |
|---|---|
| `styled_page(title, html, menu = {})` | A whole page, as the answer to a request |
| `card(title, html)` | A box with a title |
| `side_by_side([html, html])` | Parts beside each other, and below each other on a phone |
| `big_number(label, value)` | A number that matters |
| `note(words, kind = "")` | A message; the kind can be `"good"` or `"bad"` |
| `data_table(names, rows, links = [])` | A table; `links` has an address for the first cell of each row |
| `page_link(name, address)` | A link. Addresses such as `javascript:` are left out |
| `page_form(address, html, button = "Save", live = false)` | A form that is sent to your route |
| `field(label, name, value = "", kind = "text")` | A field: `"text"`, `"password"`, `"email"`, `"number"`, `"date"`, `"file"`, or `"long"` for several lines |
| `choice(label, name, options, value = "")` | One of several |
| `bar_chart(names, values)`, `line_chart(label, values)` | Charts of decimals |
| `page_style()`, `page_frame(title, html, menu)` | The two halves of `styled_page`, for the package [live](../live): `live_page(title, page_frame(title, html, menu), "/news", page_style())` |

To send files, write the form yourself: it needs `enctype="multipart/form-data"`, or `live = true`.
