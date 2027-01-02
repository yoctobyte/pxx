// A struct with a String field is copied and finalized through its layout
// descriptor. Rust gets no class RTTI, and for four months no descriptor
// either: every such program stopped with "record reference to a record
// with no RTTI". Oracle hand-computed.

struct Tag { n: i64, label: String }

fn show(t: Tag) -> i64 {
    println!("{} {}", t.label, t.n);
    return t.n;
}

fn main() {
    let mut total: i64 = 0;
    let mut i: i64 = 0;
    while i < 3 {
        let t: Tag = Tag { n: i, label: String::from("w") };
        total = total + show(t);
        i = i + 1;
    }
    println!("total {}", total);
}
