-- Hard delete of faded numbers (#341): the daily cleanup keeps every number that is on someone's
-- personal list. The primary key (USERID, PHONE) cannot answer "is PHONE on any list?", without
-- this index each of the 1.6 million candidate checks would scan the whole table.
CREATE INDEX PERSONALIZATION_PHONE_IDX ON PERSONALIZATION (PHONE);
