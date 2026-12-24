//! Relay's icons found by what they mean: a search for "delete" or "gear" (`design.icon.list`),
//! and the icon a name no icon has most likely wanted.

use super::ICONS;

/// Each icon with the words it goes by beside its own name.
const WORDS: &str = "\
home house main start|search find magnifier lookup zoom|settings gear cog preferences options config|user person profile account avatar man|users people team group members friends|\
bell notification notifications alarm reminder|mail email envelope message letter|heart like love favourite favorite health|star rating favourite favorite rate|plus add new create|minus remove subtract less|\
x close cancel cross dismiss clear|check tick done ok yes complete confirm|chevron-left back previous|chevron-right next forward disclosure|chevron-up collapse|chevron-down dropdown expand caret|\
arrow-left back previous|arrow-right next forward continue|arrow-up raise increase|arrow-down lower decrease|menu hamburger burger nav navigation|more-horizontal dots ellipsis overflow kebab|more-vertical dots kebab overflow|\
trash delete bin remove garbage rubbish|edit pencil write compose rename|copy duplicate clone|download save import|upload export|share send export|link url chain|lock secure password private|unlock open|\
eye view show visible preview watch|eye-off hide hidden invisible|calendar date day schedule event|clock time hour|camera photo picture|image photo picture gallery|file document page|folder directory|\
shopping-cart cart basket checkout buy|credit-card card payment pay|globe world web language internet earth|map-pin location place marker address|phone call telephone|message chat comment bubble speech|\
send submit paper-plane|filter funnel|sliders adjust tune equalizer controls|grid apps tiles gallery|list bullets items|play start|pause stop|refresh reload sync update|log-out logout signout exit leave|\
bookmark save saved|info information about|alert warning error danger caution triangle|help question support faq|sun light day brightness|moon dark night|wifi network internet signal|battery charge|\
terminal console shell command|code developer brackets|zap lightning bolt flash energy electricity power|cloud weather|git-branch branch version|bar-chart chart graph statistics stats analytics|\
wallet money purse|bank savings institution|receipt bill invoice|tag label price category|coins money change savings|banknote cash money bill|dollar-sign money currency price|percent discount rate|\
calculator maths sum|trending-up growth increase profit rise|trending-down loss decline decrease fall|pie-chart chart graph share budget|line-chart chart graph trend|shopping-bag shop purchase|gift present reward|\
utensils food restaurant dining eat meal fork|coffee cup drink cafe tea|car vehicle drive auto|bus transit transport|plane flight travel airplane|fuel gas petrol pump|briefcase work job business|book read library|\
graduation-cap school education student study|music song note audio|film movie cinema|tv television screen|gamepad game controller play|dumbbell gym workout fitness weight exercise|activity pulse heartbeat health|\
pill medicine drug health pharmacy|shirt clothes clothing fashion|scissors cut|wrench tool repair fix|lightbulb idea tip|droplet water drop|flame fire hot streak calories|leaf nature plant eco|umbrella insurance|\
thermometer temperature|inbox tray mail|archive box store|layers stack|external-link open launch|paperclip attach attachment|at-sign mention email|hash number channel hashtag|smile emoji happy face|\
thumbs-up like approve good|flag report milestone|award medal badge prize|target goal aim bullseye|shield security protect safe privacy|key password access|mic microphone voice record|video camera call|\
headphones audio support listen|smartphone mobile phone device|laptop computer|printer print|map directions|navigation direction gps|compass explore discover|package box parcel product delivery|truck delivery shipping|\
store shop market|database data storage|server hosting|cpu chip processor|rotate-ccw undo back|repeat loop|shuffle random|skip-forward next|skip-back previous|volume sound audio speaker|maximize fullscreen expand|\
minimize shrink|plus-circle add|check-circle success done verified|x-circle error failed|log-in login signin enter|user-plus invite follow|sparkles ai magic new|timer stopwatch|history recent past|\
panel-left sidebar|columns split layout|note memo sticky|puzzle plugin extension integration|pen-tool design draw vector|arrow-up-right open external outgoing|arrow-down-left incoming receive|\
chevrons-up-down sort select expand|sort order swap transfer|move drag reorder|circle radio dot record|square checkbox stop|bold strong text|italic text|underline text|align-left text paragraph|align-center text|\
align-right text|clipboard paste|save disk floppy|power off shutdown on|loader spinner loading progress wait|bell-off mute silent|mic-off mute|video-off camera|volume-off mute silent|wifi-off offline disconnected|\
bluetooth wireless|monitor desktop computer display screen|tablet ipad|watch wearable smartwatch|bed sleep hotel rest|building office company city apartment|bike bicycle cycling|train rail metro transit|\
ticket event coupon pass|trophy win winner prize achievement|crown premium king pro|rocket launch startup boost|bug debug error insect|rain weather|snowflake cold winter snow|wind weather air|\
mountain outdoors hike peak|palette color colour theme art paint|crop trim|scan scanner barcode|qr-code barcode|split fork divide|infinity unlimited endless|hourglass wait pending|bot robot ai assistant|\
message-square chat comment|reply respond answer|pin pinned attach";

/// The icons `query` finds, best first: those it names, then those it is a word for, then those
/// whose name or a word holds it. Several words find what every one of them does, or, when
/// nothing does, what any of them does.
pub fn icons_for(query: &str) -> Vec<&'static str> {
    let query = query.trim().to_lowercase().replace(['_', ' '], "-");
    if ICONS.contains(&query.as_str()) || query.is_empty() {
        // Named outright, with the others its name is in.
        let mut found: Vec<&'static str> = ICONS.iter().copied().filter(|name| *name == query).collect();
        found.extend(ICONS.iter().copied().filter(|name| *name != query && name.contains(&query)));
        return found;
    }
    let sought: Vec<&str> = query.split('-').filter(|word| !word.is_empty() && !matches!(*word, "icon" | "outline" | "ic")).collect();
    // A plural finds the singular's.
    let rank = |icon: &[&str], word: &str| {
        let single = word.strip_suffix('s').filter(|word| word.len() > 2).unwrap_or(word);
        let is = |has: &&str| *has == word || *has == single;
        if is(&icon[0]) || icon[0].split('-').any(|part| is(&part)) { Some(0) }
        else if icon[1..].iter().any(is) { Some(1) }
        else if word.len() > 2 && icon.iter().any(|has| has.contains(single)) { Some(2) }
        else { None }
    };
    let icons: Vec<Vec<&'static str>> = WORDS.split('|').map(|icon| icon.split_whitespace().collect()).collect();
    let best = |every: bool| {
        let mut found: Vec<(i32, &'static str)> = icons.iter().filter_map(|icon| {
            let hits: Vec<i32> = sought.iter().filter_map(|word| rank(icon, word)).collect();
            (!hits.is_empty() && (!every || hits.len() == sought.len())).then(|| (hits.iter().sum::<i32>() - 3 * hits.len() as i32, icon[0]))
        }).collect();
        found.sort_by_key(|(rank, _)| *rank);
        found.into_iter().map(|(_, name)| name).collect::<Vec<_>>()
    };
    let every = best(true);
    if every.is_empty() { best(false) } else { every }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_icon_has_its_words_and_no_other_name_has() {
        let named: Vec<&str> = WORDS.split('|').map(|icon| icon.split_whitespace().next().unwrap()).collect();
        assert_eq!(named, ICONS);
    }

    #[test]
    fn an_icon_is_found_by_what_it_means() {
        for (query, first) in [("delete", "trash"), ("Gear", "settings"), ("close", "x"), ("email", "mail"), ("bin", "trash"), ("photo", "camera"), ("magnifier", "search"),
            ("logout", "log-out"), ("shopping cart", "shopping-cart"), ("pencil", "edit"), ("wallet", "wallet"), ("arrow_left", "arrow-left"), ("offline", "wifi-off"), ("notifications", "bell")] {
            assert_eq!(icons_for(query).first(), Some(&first), "{query}: {:?}", icons_for(query));
        }
        assert!(icons_for("money").len() >= 4 && icons_for("chevron").len() == 5);
        assert_eq!(icons_for("qzx"), Vec::<&str>::new());
        assert!(icons_for("piggy savings").contains(&"bank"));
    }
}
