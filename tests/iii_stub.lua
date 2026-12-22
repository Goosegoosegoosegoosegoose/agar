-- Just enough of the grid's own library for the tests.
metro = {}
function metro.init(f, t) return {event = f, time = t, start = function() end, stop = function() end} end
