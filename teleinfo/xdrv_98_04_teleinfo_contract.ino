/*
  xdrv_98_04_teleinfo_contract.ino - Teleinfo contract management

  Copyright (C) 2026  Nicolas Bernaerts

  Version history :
    02/11/2026 v1.0 - Creation from xdrv_98_teleinfo.ino
                      Ajout du contrat HSC ETE HIVER
    07/11/2026 v2.0 - Rewrite of contract management to use
                      JSON, LittleFS and Github repository on ESP32
    03/12/2026 v2.1 - Handle total conso delta in case of contract change
    22/12/2026 v2.2 - Add key to contract JSON to force period MQTT keys 

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifdef USE_TELEINFO

#include <ArduinoJson.h>

#define TIC_CONTRACT_HTTPS_TIMEOUT          3000       // HTTPs connexion timeout (ms)
#define TIC_CONTRACT_NETWORK_TIMEOUT        20         // cancel Github update if no network after 20 seconds

// contract LittleFS directory
static const char TIC_PATH_CONTRACT[]       PROGMEM = "/contrat";

// contract database github repo URL
static const char TIC_URL_GITHUB_CONTRACT[] PROGMEM = "https://raw.githubusercontent.com/NicolasBernaerts/tasmota/refs/heads/master/teleinfo/contrat";

// Embedded contracts
// ------------------

// Inconnu
const char kTicPeriodUnknown[]         PROGMEM = "";

// Historique Base
const char kTicPeriodHistoBase[]       PROGMEM = "1|1|1|TH..|Toutes Heures";

// Historique Heure Pleine / Heure creuse
const char kTicPeriodHistoHcHp[]       PROGMEM = "1|1|0|HC..|Creuses"            "|"  "2|1|1|HP..|Pleines";

// Historique EJP
const char kTicPeriodHistoEjp[]        PROGMEM = "1|1|1|HN..|Normale"            "|"  "2|3|1|PM..|Pointe Mobile";

// Historique Tempo
const char kTicPeriodHistoTempo[]      PROGMEM =  "1|1|0|HCJB|Creuses Bleu"      "|"  "2|1|1|HPJB|Pleines Bleu" 
                                              "|" "3|2|0|HCJW|Creuses Blanc"     "|"  "4|2|1|HPJW|Pleines Blanc"
                                              "|" "5|3|0|HCJR|Creuses Rouge"     "|"  "6|3|1|HPJR|Pleines Rouge";

// Standard Base
const char kTicPeriodStdBase[]         PROGMEM = "1|1|1|BASE|Toutes Heures";

// Standard Heure Pleine / Heure creuse
const char kTicPeriodStdHcHp[]         PROGMEM = "1|1|0|HEURE CREUSE|Creuses"    "|"  "2|1|1|HEURE PLEINE|Pleines"; 

// Standard Heure Pleine / Heure creuse 12h30
const char kTicPeriodStdHcHp12h[]      PROGMEM = "1|1|0|HEURES CREUSES|Creuses"  "|"  "2|1|1|HEURES PLEINES|Pleines";

// Standard EJP
const char kTicPeriodStdEjp[]          PROGMEM = "1|1|1|HEURE NORMALE|Normale"   "|"  "2|3|1|HEURE POINTE|Pointe Mobile";

// Standard Tempo 
const char kTicPeriodStdTempo[]        PROGMEM =  "1|1|0|HC BLEU|Creuses Bleu"    "|"  "2|1|1|HP BLEU|Pleines Bleu"
                                              "|" "3|2|0|HC BLANC|Creuses Blanc"    "|"  "4|2|1|HP BLANC|Pleines Blanc"
                                              "|" "5|3|0|HC ROUGE|Creuses Rouge"    "|"  "6|3|1|HP ROUGE|Pleines Rouge";

// Standard TempoAP7
const char kTicPeriodStdTempoAP7[]     PROGMEM =  "1|1|0|HCJB|Creuses Bleu"       "|"  "2|1|1|HPJB|Pleines Bleu"
                                              "|" "3|2|0|HCJW|Creuses Blanc"      "|"  "4|2|1|HPJW|Pleines Blanc"
                                              "|" "5|3|0|HCJR|Creuses Rouge"      "|"  "6|3|1|HPJR|Pleines Rouge";

// Standard Pointe Mobile
const char kTicPeriodStdPointeMobile[] PROGMEM =  "1|1|0|HC Jnormal|Creuses Normal"  "|"  "2|1|1|HP Jnormal|Pleines Normal"
                                              "|" "3|3|0|HC Pointe|Creuses Pointe"   "|"  "4|3|1|HP Pointe|Pleines Pointe";

// Standard Super Creuses
const char kTicPeriodStdSupCreuse[]    PROGMEM = "1|1|0|H SUPER CREUSES|Super Creuses"  "|"  "2|1|0|HEURES CREUSES|Creuses"  "|" "3|1|1|HEURES PLEINES|Pleines";

// Standard Semaine / Week-end
const char kTicPeriodStdWeekEnd[]      PROGMEM = "1|1|0|HEURE WEEK-END|Week-end"    "|"  "2|1|1|HEURE SEMAINE|Semaine"; 

// Standard Semaine / Week-end
const char kTicPeriodStdHCWeekEnd[]    PROGMEM = "1|1|0|HEURE CREUSE|Creuses"    "|"  "2|1|1|HEURE PLEINE|Pleines"  "|" "3|1|0|HEURE WEEK-END|Week-end";

// Standard Zen Estival
const char kTicPeriodStdHSCEteHiver[]  PROGMEM =  "1|1|0|HSC ete|Super Creuses Eté"     "|" "2|1|0|HC ete|Creuses Eté"     "|" "3|1|1|HP ete|Pleines Eté"
                                              "|" "4|2|0|HSC Hiver|Super Creuses Hiver" "|" "5|2|0|HC Hiver|Creuses Hiver" "|" "6|2|1|HP Hiver|Pleines Hiver";

// Periods
enum TicContract                      { TIC_C_UNKNOWN, TIC_C_HIS_BASE, TIC_C_HIS_HCHP, TIC_C_HIS_EJP, TIC_C_HIS_TEMPO, TIC_C_STD_BASE,   TIC_C_STD_HCHP    , TIC_C_STD_HCHP12H, TIC_C_STD_EJP, TIC_C_STD_TEMPO, TIC_C_STD_TEMPOAP7, TIC_C_STD_POINTEMOBILE, TIC_C_STD_SUPCREUSE , TIC_C_STD_WEEKEND, TIC_C_STD_HCWEEKEND, TIC_C_STD_HSCETEHIVER, TIC_C_MAX };
const char kTicContractCode[] PROGMEM =             "|"   "_BASE"   "|"    "_HCHP"  "|"   "_EJP"   "|"   "_TEMPO"   "|"    "BASE"   "|" "H PLEINE_CREUSE" "|"   "HC-12H30"   "|"     "EJP"  "|"    "TEMPO"   "|"   "TEMP00AP7"   "|"    "Pointe Mobile"  "|" "H SUPER CREUSES" "|"    "Week-End"  "|" "HC et Week-End" "|"   "HSC ETE HIVER"                ;
const char kTicContractName[] PROGMEM =             "|"    "Base"   "|"    "HC/HP"  "|"    "EJP"   "|"    "Tempo"   "|"    "Base"   "|"      "HC/HP"      "|"  "HC/HP 12h30" "|"     "EJP"  "|"    "Tempo"   "|"   "Tempo AP7"   "|"    "Pointe Mobile"  "|"  "Super Creuses"  "|"    "Week-End"  "|" "HC et Week-End" "|"    "Zen Estival"                 ;

// association between contract index and list of periods
const char *const arr_kTicPeriod[] PROGMEM = { kTicPeriodUnknown,           // TIC_C_UNKNOWN
                                               kTicPeriodHistoBase,         // TIC_C_HIS_BASE
                                               kTicPeriodHistoHcHp,         // TIC_C_HIS_HCHP
                                               kTicPeriodHistoEjp,          // TIC_C_HIS_EJP
                                               kTicPeriodHistoTempo,        // TIC_C_HIS_TEMPO
                                               kTicPeriodStdBase,           // TIC_C_STD_BASE
                                               kTicPeriodStdHcHp,           // TIC_C_STD_HCHP
                                               kTicPeriodStdHcHp12h,        // TIC_C_STD_HCHP12H
                                               kTicPeriodStdEjp,            // TIC_C_STD_EJP
                                               kTicPeriodStdTempo,          // TIC_C_STD_TEMPO
                                               kTicPeriodStdTempoAP7,       // TIC_C_STD_TEMPOAP7
                                               kTicPeriodStdPointeMobile,   // TIC_C_STD_POINTEMOBILE
                                               kTicPeriodStdSupCreuse,      // TIC_C_STD_SUPCREUSE
                                               kTicPeriodStdWeekEnd,        // TIC_C_STD_WEEKEND
                                               kTicPeriodStdHCWeekEnd,      // TIC_C_STD_HCWEEKEND
                                               kTicPeriodStdHSCEteHiver,    // TIC_C_STD_HSCETEHIVER
                                             };

/************************************\
 *         Contract Functions
\************************************/

// init contract management data
void TeleinfoContractInit (const bool reset)
{
  uint8_t index;

  // init contract periods base
  teleinfo_sleep.day       = 0;
  teleinfo_sleep.nb_change = 0;

  // contract main data
  teleinfo_contract.changed = false;                      // flag to indicate that contract has changed
  teleinfo_contract.period  = UINT8_MAX;                  // current period index
  teleinfo_contract.phase   = 1;                          // number of phases
  teleinfo_contract.isousc  = 0;                          // contract max current per phase
  teleinfo_contract.ssousc  = 0;                          // contract max power per phase
  teleinfo_contract.str_period[0] = 0;

  teleinfo_contract_db.mode        = TIC_MODE_UNKNOWN;    // meter mode (historic, standard)
  teleinfo_contract_db.unit        = TIC_UNIT_UNKNOWN;    // default contract unit is kVA
  teleinfo_contract_db.str_code[0] = 0;
  teleinfo_contract_db.str_name[0] = 0;
  for (index = 0; index < TIC_PERIOD_MAX; index ++)
  {
    teleinfo_contract_db.arr_period[index].valid = false;
    teleinfo_contract_db.arr_period[index].level = TIC_LEVEL_NONE;
    teleinfo_contract_db.arr_period[index].hchp  = 1;
    teleinfo_contract_db.arr_period[index].str_key[0]   = 0;
    teleinfo_contract_db.arr_period[index].str_code[0]  = 0;
    teleinfo_contract_db.arr_period[index].str_label[0] = 0;
  }

  // init calendar days
  for (index = 0; index < TIC_DAY_MAX; index ++) TeleinfoCalendarReset (index);

  // if contract data should be reset
  if (reset)
  {
    // reset contract number of periods
    teleinfo_contract_db.period_qty   = 0;
    teleinfo_contract_db.previous_qty = 0;

    // reset conso data and counters
    teleinfo_conso.enabled      = false;
    teleinfo_conso_wh.today     = 0;
    teleinfo_conso_wh.yesterday = 0;
    teleinfo_conso_wh.midnight  = 0;
    teleinfo_conso_wh.total     = 0;
    teleinfo_conso_wh.delta     = 0;
    for (index = 0; index < TIC_PERIOD_MAX; index ++) teleinfo_conso_wh.index[index] = 0;

    // reset production data
    teleinfo_prod.enabled      = false;
    teleinfo_prod.cacsi        = false;
    teleinfo_prod_wh.today     = 0;
    teleinfo_prod_wh.yesterday = 0;
    teleinfo_prod_wh.midnight  = 0;
    teleinfo_prod_wh.total     = 0;
  }
}

// detect contract unit (kVA or kW)
void TeleinfoContractCodeVerify (char* pstr_code)
{
  int  index, length;
  char *pstr_char;

  // check parameters
  if (pstr_code == nullptr) return;

  // handle distributor mode
  if (teleinfo_config.distri) strcpy_P (pstr_code, PSTR ("DISTRIBUTEUR"));

  // detect Historique contracts
  else if (teleinfo_contract_db.mode == TIC_MODE_HISTORIC)
  {
    // if Base
    if (strstr_P (pstr_code, PSTR ("BASE")) != nullptr) strcpy_P (pstr_code, PSTR ("_BASE"));

    // else if HC HP
    else if (strstr_P (pstr_code, PSTR ("HC")) != nullptr) strcpy_P (pstr_code, PSTR ("_HCHP"));

    // else if Tempo
    else if (strstr_P (pstr_code, PSTR ("BBR")) != nullptr) strcpy_P (pstr_code, PSTR ("_TEMPO"));

    // else if EJP
    else if (strstr_P (pstr_code, PSTR ("EJP")) != nullptr) strcpy_P (pstr_code, PSTR ("_EJP"));
  }

  // else replace / and . by _
  else
  {
    length = strlen (pstr_code);
    for (index = 0; index < length; index ++)
      if ((pstr_code[index] == '/') || (pstr_code[index] == '.')) pstr_code[index] = '_';
  }
}

// get contract name
void TeleinfoContractGetName (char* pstr_name, size_t size_name)
{
  // check parameter
  if (pstr_name == nullptr) return;
  if (size_name == 0) return;

  // set contract label
  strlcpy (pstr_name, teleinfo_contract_db.str_name, size_name);
}

// handle contract data update
bool TeleinfoContractUpdate ()
{
  bool is_valid = true;
  char str_contract[TIC_CONTRACT_CODE_SIZE]; 

  // if message contract code not defined, ignore
  if (strlen (teleinfo_message.str_contract) == 0) return false;

  // verify and cleanup contract code (BBRx, /, . and distributor mode)
  strcpy (str_contract, teleinfo_message.str_contract);
  TeleinfoContractCodeVerify (str_contract);

  // if first contract update
  if (teleinfo_contract_db.str_code[0] == 0)
  {
    // load contract
    is_valid = TeleinfoContractLoad (str_contract);

    // if new contract loaded, load conso and prod counters
    if (is_valid) TeleinfoDriverLoadData ();
  }
  
  // else if contrat change
  else if (teleinfo_sleep.nb_change > TIC_NEW_CONTRACT_TRIGGER)
  {
    // init all data, without reset
    TeleinfoContractInit (false);

    // reset counters
    //TeleinfoDriverResetData ();

    // reset graph data
#ifdef USE_TELEINFO_GRAPH
    TeleinfoGraphDataInit ();
#endif    // USE_TELEINFO_GRAPH

    // log
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Changement de contrat"));

    // load new contract
    is_valid = TeleinfoContractLoad (str_contract);
  }

  // else if new contract detected
  else if (strcmp (teleinfo_contract_db.str_code, str_contract) != 0)
  {
    // increment contrat change counter
    is_valid = false;
    teleinfo_sleep.nb_change ++;

    // log
    if (teleinfo_sleep.nb_change == 1) AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Nouveau contrat %s détecté"), str_contract);
  }
  
  // else no change
  else teleinfo_sleep.nb_change = 0;

  return is_valid;
}

/************************************\
 *         Period Functions
\************************************/

// update periods from a description string (return index of period starting from 1)
uint8_t TeleinfoContractPeriodGenerate (const char *pstr_description)
{
  bool    extract;
  uint8_t index, type, period;
  char    str_text[TIC_PERIOD_LABEL_SIZE];

  // check parameter
  if (pstr_description == nullptr) return 0;
  
  // string analysis
  index   = 0;
  period  = 0;
  extract = true;
  while (extract)
  {
    // extract data
    type = index % 5;
    GetTextIndexed (str_text, sizeof (str_text), index, pstr_description);
    extract = ((period < TIC_PERIOD_MAX) && (strlen (str_text) > 0));

    // extract data
    if (extract) switch (type)
    {
      case 0:   // period
        period = (uint8_t)atoi (str_text) - 1;  
        break;          
      case 1:   // level
        teleinfo_contract_db.arr_period[period].level = (uint8_t)atoi (str_text); 
        break;          
      case 2:   // hc/hp
        teleinfo_contract_db.arr_period[period].hchp  = (uint8_t)atoi (str_text);
        break; 
      case 3:   // code
        strlcpy (teleinfo_contract_db.arr_period[period].str_code, str_text, TIC_PERIOD_CODE_SIZE);
        teleinfo_contract_db.arr_period[period].valid = true;
        break;     
      case 4:   // label
        strlcpy (teleinfo_contract_db.arr_period[period].str_label, str_text, TIC_PERIOD_LABEL_SIZE); 
        AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Periode %u = code %s, level %u, hchp %u"), period + 1, teleinfo_contract_db.arr_period[period].str_code, teleinfo_contract_db.arr_period[period].level, teleinfo_contract_db.arr_period[period].hchp);
        break;
    }

    // increment
    index++;
  }

  // return last period index (starting from 1)
  if (period < TIC_PERIOD_MAX) period++;
    else period = 0;

  return period;
}

// detect HC or HP from period code
uint8_t TeleinfoContractPeriodDetectHcHp (const char* pstr_code)
{
  uint8_t hchp = 1;

  // detect HC
  if (strstr_P (pstr_code, PSTR ("HC")) != nullptr) hchp = 0;
    else if (strstr_P (pstr_code, PSTR ("CREUSE")) != nullptr) hchp = 0;

  return hchp;
}

// detect period level from period code
uint8_t TeleinfoContractPeriodDetectLevel (const char* pstr_code)
{
  uint8_t level = TIC_LEVEL_BLUE;       // by default, blue period

  if (strstr_P (pstr_code, PSTR ("NORMAL"))          != nullptr) level = TIC_LEVEL_BLUE;
    else if (strstr_P (pstr_code, PSTR ("BLEU"))     != nullptr) level = TIC_LEVEL_BLUE;
    else if (strstr_P (pstr_code, PSTR ("BLAN"))     != nullptr) level = TIC_LEVEL_WHITE;
    else if (strstr_P (pstr_code, PSTR ("ROUG"))     != nullptr) level = TIC_LEVEL_RED;
    else if (strstr_P (pstr_code, PSTR ("JB"))       != nullptr) level = TIC_LEVEL_BLUE;
    else if (strstr_P (pstr_code, PSTR ("JW"))       != nullptr) level = TIC_LEVEL_WHITE;
    else if (strstr_P (pstr_code, PSTR ("JR"))       != nullptr) level = TIC_LEVEL_RED;
    else if (strstr_P (pstr_code, PSTR ("PM"))       != nullptr) level = TIC_LEVEL_RED;
    else if (strstr_P (pstr_code, PSTR ("POINTE"))   != nullptr) level = TIC_LEVEL_RED;
    else if (strstr_P (pstr_code, PSTR ("WEEK-END")) != nullptr) level = TIC_LEVEL_BLUE;
    else if (strstr_P (pstr_code, PSTR ("WEEKEND"))  != nullptr) level = TIC_LEVEL_BLUE;
    else if (strcmp_P (pstr_code, PSTR ("P"))        == 0      ) level = TIC_LEVEL_RED;

  return level;
}

// get period profile
void TeleinfoContractPeriodGetProfile (char* pstr_profile, size_t size_profile) { TeleinfoContractPeriodGetProfile (pstr_profile, size_profile, teleinfo_contract.period); }
void TeleinfoContractPeriodGetProfile (char* pstr_profile, size_t size_profile, const uint8_t period)
{
  char str_level[4];

  // check parameter
  if (pstr_profile == nullptr) return;
  if (size_profile < 6) return;
  if (period >= TIC_PERIOD_MAX) return;

  // look for period code according to contract
  if (teleinfo_contract_db.period_qty < period + 1) GetTextIndexed (pstr_profile, sizeof (pstr_profile), TIC_LEVEL_NONE, kTeleinfoLevelShort);
    else if (!teleinfo_contract_db.arr_period[period].valid) GetTextIndexed (pstr_profile, sizeof (pstr_profile), TIC_LEVEL_NONE, kTeleinfoLevelShort);
    else 
    {
      GetTextIndexed (pstr_profile, sizeof (pstr_profile), teleinfo_contract_db.arr_period[period].hchp, kTeleinfoHourShort);
      GetTextIndexed (str_level, sizeof (str_level), teleinfo_contract_db.arr_period[period].level, kTeleinfoLevelShort);
      strcat (pstr_profile, str_level);
    }
}

// get period code
void TeleinfoContractPeriodGetCode (char* pstr_code, size_t size_code) { TeleinfoContractPeriodGetCode (pstr_code, size_code, teleinfo_contract.period); }
void TeleinfoContractPeriodGetCode (char* pstr_code, size_t size_code, const uint8_t period)
{
  // check parameter
  if (pstr_code == nullptr) return;
  if (size_code == 0) return;
  if (period >= TIC_PERIOD_MAX) return;

  // look for period code
  if (teleinfo_contract_db.period_qty < period + 1) pstr_code[0] = 0;
    else if (!teleinfo_contract_db.arr_period[period].valid) sprintf_P (pstr_code, PSTR ("PERIOD%u"), period + 1);
    else strlcpy (pstr_code, teleinfo_contract_db.arr_period[period].str_code, size_code);
}

// get period key
void TeleinfoContractPeriodGetKey (char* pstr_key, size_t size_key) { TeleinfoContractPeriodGetCode (pstr_key, size_key, teleinfo_contract.period); }
void TeleinfoContractPeriodGetKey (char* pstr_key, size_t size_key, const uint8_t period)
{
  // check parameter
  if (pstr_key == nullptr) return;
  if (size_key == 0) return;
  if (period >= TIC_PERIOD_MAX) return;

  // if period is valid and key is defined, get key
  if (teleinfo_contract_db.arr_period[period].valid && (teleinfo_contract_db.arr_period[period].str_key[0] != 0)) strcpy (pstr_key, teleinfo_contract_db.arr_period[period].str_key);

  // else get code
  else TeleinfoContractPeriodGetCode (pstr_key, size_key, period);
}

// get period label
void TeleinfoContractPeriodGetLabel (char* pstr_name, const size_t size_name) { TeleinfoContractPeriodGetLabel (pstr_name, size_name, teleinfo_contract.period); }
void TeleinfoContractPeriodGetLabel (char* pstr_name, const size_t size_name, const uint8_t period)
{
  // check parameter
  if (pstr_name == nullptr) return;
  if (size_name == 0) return;
  if (period >= TIC_PERIOD_MAX) return;

  // look for period label
    if (!teleinfo_contract_db.arr_period[period].valid) sprintf_P (pstr_name, PSTR ("Période %u"), period + 1);
    else strlcpy (pstr_name, teleinfo_contract_db.arr_period[period].str_label, size_name);
}

// get period level
uint8_t TeleinfoContractPeriodGetLevel () { return TeleinfoContractPeriodGetLevel (teleinfo_contract.period); }
uint8_t TeleinfoContractPeriodGetLevel (const uint8_t period)
{
  uint8_t value;

  if (period >= TIC_PERIOD_MAX) value = TIC_LEVEL_NONE;
    else if (teleinfo_contract_db.period_qty < period + 1) value = TIC_LEVEL_NONE;
    else if (!teleinfo_contract_db.arr_period[period].valid) value = TIC_LEVEL_NONE;
    else value = teleinfo_contract_db.arr_period[period].level;

  return value;
}

// get period HP status
uint8_t TeleinfoContractPeriodGetHP () { return TeleinfoContractPeriodGetHP (teleinfo_contract.period); }
uint8_t TeleinfoContractPeriodGetHP (const uint8_t period)
{
  uint8_t value;

  if (period >= TIC_PERIOD_MAX) value = TIC_HOUR_HP;
    else if (teleinfo_contract_db.period_qty < period + 1) value = TIC_HOUR_HP;
    else if (!teleinfo_contract_db.arr_period[period].valid) value = TIC_HOUR_HP;
    else value = teleinfo_contract_db.arr_period[period].hchp;

  return value;
}

// update contract period
bool TeleinfoContractPeriodUpdate ()
{
  bool    new_period = false;
  uint8_t index, period, hchp, level;

  // if message period is undefined, ignore
  if (teleinfo_message.str_period[0] == 0) return false;

  // look for period index in period code list
  period = UINT8_MAX;
  for (index = 0; index < TIC_PERIOD_MAX; index ++)
    if (strcmp (teleinfo_contract_db.arr_period[index].str_code, teleinfo_message.str_period) == 0) period = index;

  // if period unknown, try to detect period specs
  if (period == UINT8_MAX) 
  {
    // detect period specs
    period = teleinfo_message.period;
    level  = TeleinfoContractPeriodDetectLevel (teleinfo_message.str_period);
    hchp   = TeleinfoContractPeriodDetectHcHp  (teleinfo_message.str_period);

    // log new period
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Période %s, index %u, valid %u"), teleinfo_message.str_period, teleinfo_message.period, teleinfo_contract_db.arr_period[period].valid);

    // if period is unknown
    if ((period < TIC_PERIOD_MAX) && !teleinfo_contract_db.arr_period[period].valid)
    {
      // new period detected
      new_period = true;

      // update contract code and label
      teleinfo_contract_db.arr_period[period].str_key[0] = 0;
      strlcpy (teleinfo_contract_db.arr_period[period].str_code,  teleinfo_message.str_period, TIC_PERIOD_CODE_SIZE);
      strlcpy (teleinfo_contract_db.arr_period[period].str_label, teleinfo_message.str_period, TIC_PERIOD_LABEL_SIZE);

      // update contract validity, period level, hchp and period quantity
      teleinfo_contract_db.arr_period[period].valid = true;
      teleinfo_contract_db.arr_period[period].level = level;
      teleinfo_contract_db.arr_period[period].hchp  = hchp;

      // update period quantity
      TeleinfoContractUpdatePeriodQuantity (max (teleinfo_contract_db.period_qty, (uint8_t)(period + 1)));

      // publish updated calendar
      if (teleinfo_config.calendar) teleinfo_meter.json.data = true;

#ifdef USE_UFILESYS
      // save contract JSON with new period
      TeleinfoContractSaveToLittleFS ();
#endif    // USE_UFILESYS

#ifdef USE_TELEINFO_HASS
      // trigger home assistant new contract declaration
      TeleinfoHomeAssistantDeclare ();
#endif    // USE_TELEINFO_HASS

      // log
      AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Nouvelle période %s (index %u, level %u, hchp %u), %u périodes connues"), teleinfo_message.str_period, period + 1, level, hchp, teleinfo_contract_db.period_qty);
    }
  }

  // if still no period index, ignore
  if ((period < TIC_PERIOD_MAX) && (teleinfo_contract.period != period))
  {
    // new period detected
    new_period = true;

    // update today's slot
    TeleinfoCalendarSetDailyCalendar (TIC_DAY_TODAY, period);

    // update contract current period
    teleinfo_contract.period = period;
    strcpy (teleinfo_contract.str_period, teleinfo_message.str_period);

    // log period change
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Changement de période %s (index %u, level %u, hchp %u)"), teleinfo_contract_db.arr_period[period].str_label, period + 1, teleinfo_contract_db.arr_period[period].level, teleinfo_contract_db.arr_period[period].hchp);
  }

  return new_period;
}

void TeleinfoContractUpdatePeriodQuantity (const uint8_t quantity)
{
  uint8_t index;

  // init global conso counter delta
  teleinfo_conso_wh.delta = 0;

  // if not set, set previous quantity to new quantity
  if (teleinfo_contract_db.previous_qty == 0) teleinfo_contract_db.previous_qty = quantity;

  // add total of previous periods
  for (index = 0; index < teleinfo_contract_db.previous_qty; index ++) teleinfo_conso_wh.delta += teleinfo_conso_wh.index[index];

  // substract total of new contract periods
  for (index = 0; index < quantity; index ++) teleinfo_conso_wh.delta -= teleinfo_conso_wh.index[index];

  // set contract period quantity reference
  teleinfo_contract_db.previous_qty = quantity;
  teleinfo_contract_db.period_qty   = quantity;
}

/****************************************\
 *           Embedded contract
\****************************************/

// load contract data from database
bool TeleinfoContractLoad (const char* pstr_code)
{
  bool loaded  = false;
  bool timeout = false;
  bool network, download;

  // reset current period
	teleinfo_contract.period = UINT8_MAX;
	teleinfo_contract.str_period[0] = 0;

  // on LittleFS device, look for contract in LittleFS JSON database
#ifdef USE_UFILESYS
  loaded = TeleinfoContractLoadFromLittleFS (pstr_code);
#endif    // USE_UFILESYS

  // if not found and distributor contract, prepare generic data
  if (!loaded && teleinfo_config.distri) loaded = TeleinfoContractLoadDistributor (pstr_code);

#ifdef ESP32
  // if not loaded, check for Github database update
  if (!loaded)
  {
    // if network is up
    if (!TasmotaGlobal.global_state.network_down)
    {
      // try to download contract from Github repository
      download = TeleinfoContractDownloadFromGithub (pstr_code);

      // if downloaded, look for contract in local JSON database
      if (download) loaded = TeleinfoContractLoadFromLittleFS (pstr_code);
    }

    // else, set 20 seconds timeout before starting auto-discovery
    else timeout = (TasmotaGlobal.uptime > TIC_CONTRACT_NETWORK_TIMEOUT); 
  }
#endif    // ESP32

  // if needed, load contract from ROM database
  if (!loaded && timeout) loaded = TeleinfoContractLoadFromFirmware (pstr_code);

  return loaded;
}

#ifdef USE_UFILESYS

// load contract JSON from /contrat
bool TeleinfoContractLoadFromLittleFS (const char* pstr_code)
{
  bool         valid;
  bool         result = false;
  int          index, value;
  const char  *pstr_data;
  char         str_path[32];
  String       str_contract;
  File         file;
  JsonArray    arr_period;
  JsonDocument json_result;

  // check parameter
  if (pstr_code == nullptr) return false;
  if (strlen (pstr_code) == 0) return false;

  // if needed, create contract directory
  strcpy_P (str_path, TIC_PATH_CONTRACT);
  if (!ffsp->exists (str_path)) ffsp->mkdir(str_path);

  // set contract JSON filename
  snprintf_P (str_path, sizeof (str_path), PSTR ("%s/%s.json"), TIC_PATH_CONTRACT, pstr_code);

  // if contract file exists, load data
  if (ffsp->exists (str_path))
  {
    // open file in write mode
    file = ffsp->open (str_path, "r");
    result = (file > 0);
    if (result) 
    {
      // read contract from JSON
      str_contract = file.readString ();
      deserializeJson (json_result, str_contract.c_str ());
      file.close ();

      // get contract code
      pstr_data = json_result[F ("code")].as<const char*>();
      if (pstr_data != nullptr) strcpy (teleinfo_contract_db.str_code, pstr_data);

      // get contract label
      pstr_data = json_result[F ("name")].as<const char*>();
      if (pstr_data != nullptr) strcpy (teleinfo_contract_db.str_name, pstr_data);

      // get contract mode
      pstr_data = json_result[F ("type")].as<const char*>();
      if (pstr_data != nullptr) 
      {
        value = GetCommandCode (str_path, sizeof (str_path), pstr_data, kTeleinfoModeName);
        if (value > 0) teleinfo_contract_db.mode = (uint8_t)value;
      }

      // get contract unit
      pstr_data = json_result[F ("unit")].as<const char*>();
      if (pstr_data != nullptr) 
      {
        value = GetCommandCode (str_path, sizeof (str_path), pstr_data, kTeleinfoContractUnit);
        if (value > 0) teleinfo_contract_db.unit = (uint8_t)value;
      }

      // load periods
      TeleinfoContractUpdatePeriodQuantity (json_result[F ("period")].as<unsigned int>());
      arr_period = json_result[F ("periods")].as<JsonArray>();

      // log
      AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat %s chargé depuis JSON"), teleinfo_contract_db.str_code);

      // loop thru periods
      for (index = 0; index < teleinfo_contract_db.period_qty; index ++)
      {
        valid = true;

        // period key, code and label
        pstr_data = arr_period[index][F ("key")].as<const char*>();
        if (pstr_data != nullptr) strcpy (teleinfo_contract_db.arr_period[index].str_key, pstr_data);

        // period code
        pstr_data = arr_period[index][F ("code")].as<const char*>();
        if (pstr_data != nullptr) strcpy (teleinfo_contract_db.arr_period[index].str_code, pstr_data);
          else valid = false;

        // period label
        pstr_data = arr_period[index][F ("label")].as<const char*>();
        if (pstr_data != nullptr) strcpy (teleinfo_contract_db.arr_period[index].str_label, pstr_data);
          else valid = false;

        // period level
        pstr_data = arr_period[index][F ("level")].as<const char*>();
        if (pstr_data != nullptr) 
        {
          value = GetCommandCode (str_path, sizeof (str_path), pstr_data, kTeleinfoLevelJson);
          if (value >= 0) teleinfo_contract_db.arr_period[index].level = (uint8_t)value;
        }
        else valid = false;

        // period type
        pstr_data = arr_period[index][F ("type")].as<const char*>();
        if (pstr_data != nullptr) 
        {
          value = GetCommandCode (str_path, sizeof (str_path), pstr_data, kTeleinfoHourJson);
          if (value >= 0) teleinfo_contract_db.arr_period[index].hchp = (uint8_t)value;
        }
        else valid = false;

        // validate period
        teleinfo_contract_db.arr_period[index].valid = valid;

        // log
        if (valid) AddLog (LOG_LEVEL_INFO, PSTR ("TIC: - période %u - %s"), index + 1, teleinfo_contract_db.arr_period[index].str_label);
      }
    }
  }

  return result;
}

// save JSON in /contrat
void TeleinfoContractSaveToLittleFS ()
{
  uint8_t index;
  char    str_array[8];
  char    str_key[16];
  char    str_value[32];
  String  str_contract;
  File    file;
  JsonDocument json;

  // gerenal contract data
  strcpy_P (str_key, PSTR ("code"));
  json[str_key] = teleinfo_contract_db.str_code;
  strcpy_P (str_key, PSTR ("name"));
  json[str_key] = teleinfo_contract_db.str_name;
  strcpy_P (str_key, PSTR ("type"));
  GetTextIndexed (str_value, sizeof (str_value), teleinfo_contract_db.mode, kTeleinfoModeName);
  json[str_key] = str_value;
  strcpy_P (str_key, PSTR ("unit"));
  GetTextIndexed (str_value, sizeof (str_value), teleinfo_contract_db.unit, kTeleinfoContractUnit);
  json[str_key] = str_value;
  strcpy_P (str_key, PSTR ("period"));
  json[str_key] = teleinfo_contract_db.period_qty;
  
  // period array
  strcpy_P (str_array, PSTR ("periods"));
  for (index = 0; index < teleinfo_contract_db.period_qty; index ++)
  {
    strcpy_P (str_key, PSTR ("code"));
    json[str_array][index][str_key] = teleinfo_contract_db.arr_period[index].str_code;
    strcpy_P (str_key, PSTR ("level"));
    GetTextIndexed (str_value, sizeof (str_value), teleinfo_contract_db.arr_period[index].level, kTeleinfoLevelJson);
    json[str_array][index][str_key] = str_value;
    strcpy_P (str_key, PSTR ("type"));
    GetTextIndexed (str_value, sizeof (str_value), teleinfo_contract_db.arr_period[index].hchp, kTeleinfoHourJson);
    json[str_array][index][str_key] = str_value;
    strcpy_P (str_key, PSTR ("label"));
    json[str_array][index][str_key] = teleinfo_contract_db.arr_period[index].str_label;
    strcpy_P (str_key, PSTR ("key"));
    json[str_array][index][str_key] = teleinfo_contract_db.arr_period[index].str_key;
  }

  // if needed, create contract directory
  strcpy_P (str_value, TIC_PATH_CONTRACT);
  if (!ffsp->exists (str_value)) ffsp->mkdir(str_value);

  // serialize and save
  serializeJson (json, str_contract);

  // open file in write mode
  snprintf_P (str_value, sizeof (str_value), PSTR ("%s/%s.json"), TIC_PATH_CONTRACT, teleinfo_contract_db.str_code);
  file = ffsp->open (str_value, "w");
  if (file > 0) 
  {
    // write contract
    file.write ((uint8_t*)str_contract.c_str (), str_contract.length ());
    file.close ();

    // log
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat mis à jour sous %s"), str_value);
  }
}

#endif    // UFILESYS

#ifdef ESP32

// try to download contract definition from GitHub repository
bool TeleinfoContractDownloadFromGithub (const char* pstr_code)
{
  bool   is_ok, download;
  int    http_code;
  char   str_path[32];
  char   str_url[128];
  String str_contract;
  File   file;
  HTTPClientLight *phttp;

  // check parameter
  if (pstr_code == nullptr) return false;
  if (strlen (pstr_code) == 0) return false;

  // if contract directory absent, ignore
  strcpy_P (str_path, TIC_PATH_CONTRACT);
  if (!ffsp->exists (str_path)) return false;

  // init
  download = false;

  // set contract JSON filename
  snprintf_P (str_path, sizeof (str_path), PSTR ("%s/%s.json"), TIC_PATH_CONTRACT, pstr_code);

  // generate URL
  snprintf_P (str_url, sizeof (str_url), PSTR ("%s/%s.json"), TIC_URL_GITHUB_CONTRACT, pstr_code);
  AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat récupéré depuis %s"), str_url);

  // create connexion
  phttp = new HTTPClientLight ();
  is_ok = (phttp != nullptr);
  if (is_ok)
  {
    // connexion
    is_ok = phttp->begin (UrlEncode (str_url).c_str ());
    if (is_ok)
    {
      // set redirection management, timeout and headers
      phttp->setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
      phttp->setTimeout (TIC_CONTRACT_HTTPS_TIMEOUT);
      phttp->addHeader (F ("Accept"), F ("application/json"), false, true);

      // connexion
      http_code = phttp->GET ();

      // if success, collect result
      is_ok = ((http_code == HTTP_CODE_OK) || (http_code == HTTP_CODE_MOVED_PERMANENTLY));
      if (is_ok) str_contract = phttp->getString ();
    
      // end connexion
      phttp->end ();
      
      // log
      if (is_ok) AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat %s reçu [%d]"), pstr_code, http_code);
        else AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Aucune donnée reçue [%d]"), http_code);
    }

    else AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Erreur début connexion Github"));

    // delete connexion
    delete phttp;
  }
  else AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Erreur création connexion Github"));
  
  // if contract downloaded, write to littleFS
  if (!str_contract.isEmpty ())
  {
    // open file in write mode
    file = ffsp->open (str_path, "w");
    download = (file > 0);
    if (download) 
    {
      // write contract
      file.write ((uint8_t*)str_contract.c_str (), str_contract.length ());
      file.close ();

      // log
      AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat sauvé sous %s"), str_path);
    }
  }

  return download;
}

#endif    // ESP32

// load contract from firmware embedded database
bool TeleinfoContractLoadFromFirmware (const char* pstr_code)
{
  int  index;
  char str_text[32];
  
  // check parameter
  if (pstr_code == nullptr) return false;
  if (strlen (pstr_code) == 0) return false;

  // look for known contract
	index = GetCommandCode (str_text, sizeof (str_text), pstr_code, kTicContractCode);
	if (index == -1) index = TIC_C_UNKNOWN;

  // if contract is known
  if (index != TIC_C_UNKNOWN)
  {
    // set contract code
  	strlcpy (teleinfo_contract_db.str_code, pstr_code, sizeof (teleinfo_contract_db.str_code));

    // contract name
    GetTextIndexed (teleinfo_contract_db.str_name, sizeof (teleinfo_contract_db.str_name), index, kTicContractName);

    // load contract periods
    TeleinfoContractUpdatePeriodQuantity (TeleinfoContractPeriodGenerate (arr_kTicPeriod[index]));

    // unit is kW for PME/PMI and Emeraude contracts, else kVA
    if ((teleinfo_contract_db.mode == TIC_MODE_PMEPMI) || (teleinfo_contract_db.mode == TIC_MODE_EMERAUDE)) teleinfo_contract_db.unit = TIC_UNIT_KW;
      else teleinfo_contract_db.unit = TIC_UNIT_KVA;

    // log
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat %s depuis firmware, %u périodes"), teleinfo_contract_db.str_code, teleinfo_contract_db.period_qty);
  }

  // else contract unknown
  else
  {
    // set contract code and name
  	strlcpy (teleinfo_contract_db.str_code, pstr_code, sizeof (teleinfo_contract_db.str_code));
    snprintf_P (teleinfo_contract_db.str_name, sizeof (teleinfo_contract_db.str_name), PSTR ("Inconnu %s"), pstr_code);

    // unit is unknown
    teleinfo_contract_db.unit = TIC_UNIT_UNKNOWN;

    // log
    AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat %s inconnu"), teleinfo_contract_db.str_code);
  }

  return true;
}

// load contract made for generic distributor indexes
bool TeleinfoContractLoadDistributor (const char* pstr_code)
{
  int  index;
  char str_text[32];
  
  // check parameter
  if (pstr_code == nullptr) return false;
  if (strlen (pstr_code) == 0) return false;

  // set contract code and name
	strlcpy (teleinfo_contract_db.str_code, pstr_code, sizeof (teleinfo_contract_db.str_code));
  strcpy_P (teleinfo_contract_db.str_name, PSTR ("Contrat Distributeur"));

  // set default unit to kVA
  teleinfo_contract_db.unit = TIC_UNIT_KVA;

  // set period quantity to 4
  TeleinfoContractUpdatePeriodQuantity (4);

  // set all 4 periods
  for (index = 0; index < teleinfo_contract_db.period_qty; index ++)
  {
    teleinfo_contract_db.arr_period[index].valid = true;
    teleinfo_contract_db.arr_period[index].level = TIC_LEVEL_BLUE;
    teleinfo_contract_db.arr_period[index].hchp  = TIC_HOUR_HP;
    sprintf_P (teleinfo_contract_db.arr_period[index].str_code,  PSTR ("PERIOD%d"),   index + 1);
    sprintf_P (teleinfo_contract_db.arr_period[index].str_label, PSTR ("Période %d"), index + 1);
  }

  // log
  AddLog (LOG_LEVEL_INFO, PSTR ("TIC: Contrat distributeur, 4 périodes"), teleinfo_contract_db.str_code);

#ifdef USE_UFILESYS
  // save JSON contract on LittleFS
  TeleinfoContractSaveToLittleFS ();
#endif    // USE_UFILESYS

  return true;
}

#endif    // USE_TELEINFO
