import QtQuick
import OpenWave.Contacts 1.0

// The people behind phone numbers, as far as the user lets Phone see the contacts
Contacts {
    id: people

    // The numbers that are on the screen
    property var numbers: []
    // {id, name} for each number that has been looked up, both empty if nobody has it
    property var known: ({})
    property int turn: 0

    function nameOf(number) {
        const person = known[number]
        return person ? person.name : ""
    }

    // Its address for the Contacts app, which makes a new contact if nobody has the number
    function addressOf(number) {
        const person = known[number]
        return "openwave-contact:" + (person && person.id ? encodeURIComponent(person.id)
                                                          : "new?number=" + encodeURIComponent(number))
    }

    // Until the answer is there, the names from before stay.
    function find(again) {
        if (status !== Contacts.Ready)
            return
        // Shorter numbers are services of the operator. The contacts service takes 2000 numbers at a time.
        const wanted = numbers.filter(number => number.length > 2 && (again || !known[number])).slice(0, 2000)
        if (!wanted.length)
            return
        const asked = ++turn
        match(wanted, (found, error) => {
            if (asked !== turn || error)
                return
            const next = again ? {} : Object.assign({}, known)
            wanted.forEach((number, index) => {
                next[number] = {id: found[index].id || "", name: found[index].name || ""}
            })
            known = next
            find(false)
        })
    }

    onNumbersChanged: find(false)
    onChanged: find(true)
    onStatusChanged: {
        if (status === Contacts.Ready)
            find(true)
        else if (status === Contacts.NoAccess)
            known = {}
    }
}
